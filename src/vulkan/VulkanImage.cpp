// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// VulkanImage.cpp

#include "../../include/vkvw/vulkan/VulkanImage.h"

#include "../../include/vkvw/core/Assert.h"
#include "vkvw/vulkan/VulkanUtils.h"

namespace vkvw
{
    Image::Image(Context& context, const ImageDesc& desc) : context(context)
    {
        extent = desc.extent;
        viewType = desc.viewType;
        format = desc.format;
        aspectFlags = desc.aspectFlags;
        layout = desc.layout;
        access = desc.access;
        arrayLayers = desc.arrayLayers;
        mipLevels = desc.mipLevels;
        stage = desc.stage;
        imageType = desc.imageType;
        samples = desc.samples;
        tiling = desc.tiling;
        memoryUsage = desc.memoryUsage;
        usage = desc.usage;
        flags = desc.flags;


        VkImageCreateInfo imageInfo{};
        imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
        imageInfo.extent = extent;
        imageInfo.format = format;
        imageInfo.arrayLayers = arrayLayers;
        imageInfo.mipLevels = mipLevels;
        imageInfo.flags = flags;

        const bool usePreinitialized = (desc.layout == VK_IMAGE_LAYOUT_PREINITIALIZED &&
            desc.tiling == VK_IMAGE_TILING_LINEAR);
        layout = usePreinitialized ? VK_IMAGE_LAYOUT_PREINITIALIZED : VK_IMAGE_LAYOUT_UNDEFINED;

        imageInfo.initialLayout = layout;
        imageInfo.imageType = imageType;
        imageInfo.samples = samples;
        imageInfo.tiling = tiling;
        imageInfo.usage = usage;
        imageInfo.pNext = nullptr;

        if (viewType == VK_IMAGE_VIEW_TYPE_CUBE || viewType == VK_IMAGE_VIEW_TYPE_CUBE_ARRAY)
        {
            imageInfo.flags |= VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT;
        }

        VmaAllocationCreateInfo allocInfo{};
        allocInfo.usage = desc.memoryUsage;

        ENGINE_ASSERT(desc.extent.width > 0 && desc.extent.height > 0 && desc.extent.depth > 0, "Invalid image extent");
        ENGINE_ASSERT(desc.format != VK_FORMAT_UNDEFINED, "Image format must not be VK_FORMAT_UNDEFINED");
        ENGINE_ASSERT(desc.mipLevels > 0 && desc.arrayLayers > 0, "mipLevels and arrayLayers must be >= 1");

        VkResult res = vmaCreateImage(context.Allocator(), &imageInfo, &allocInfo, &image, &allocation, nullptr);
        ENGINE_VERIFY(res == VK_SUCCESS, "Failed to create VkImage");
        ENGINE_ASSERT(aspectFlags != 0, "aspectFlags must be set when creating an image view");

        vmaGetAllocationInfo(context.Allocator(), allocation, &allocationInfo);

        VkImageViewCreateInfo viewInfo{};
        viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        viewInfo.format = format;
        viewInfo.viewType = viewType;
        viewInfo.image = image;
        viewInfo.subresourceRange = {
            .aspectMask = aspectFlags,
            .baseMipLevel = 0,
            .levelCount = mipLevels,
            .baseArrayLayer = 0,
            .layerCount = arrayLayers
        };

        res = vkCreateImageView(context.Device(), &viewInfo, nullptr, &view);
        ENGINE_VERIFY(res == VK_SUCCESS, "Failed to create image view");
    }

    Image::Image(Context& context, VkImage swapchainImage, VkFormat vulkanFormat, VkExtent2D vulkanExtent)
        : context(context),
          image(swapchainImage),
          extent{vulkanExtent.width, vulkanExtent.height, 1},
          viewType(VK_IMAGE_VIEW_TYPE_2D),
          imageType(VK_IMAGE_TYPE_2D),
          format(vulkanFormat),
          usage(VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT),
          aspectFlags(VK_IMAGE_ASPECT_COLOR_BIT),
          mipLevels(1),
          arrayLayers(1),
          ownsImage(false)
    {
        VkImageViewCreateInfo viewInfo{};
        viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        viewInfo.image = image;
        viewInfo.viewType = viewType;
        viewInfo.format = format;
        viewInfo.subresourceRange = {
            .aspectMask = aspectFlags,
            .baseMipLevel = 0,
            .levelCount = 1,
            .baseArrayLayer = 0,
            .layerCount = 1
        };

        VkResult res = vkCreateImageView(context.Device(), &viewInfo, nullptr, &view);
        ENGINE_VERIFY(res == VK_SUCCESS, "Failed to create swapchain image view");
    }

    Image::Image(Image&& other) noexcept
        : context(other.context),
          image(other.image),
          allocation(other.allocation),
          view(other.view),
          subresourceViews(std::move(other.subresourceViews)),
          extent(other.extent),
          viewType(other.viewType),
          imageType(other.imageType),
          format(other.format),
          samples(other.samples),
          tiling(other.tiling),
          usage(other.usage),
          aspectFlags(other.aspectFlags),
          mipLevels(other.mipLevels),
          arrayLayers(other.arrayLayers),
          bindlessIndex(other.bindlessIndex),
          ownsImage(other.ownsImage),
          memoryUsage(other.memoryUsage),
          layout(other.layout),
          stage(other.stage),
          access(other.access)
    {
        other.image = VK_NULL_HANDLE;
        other.allocation = VK_NULL_HANDLE;
        other.view = VK_NULL_HANDLE;
        other.ownsImage = false;
    }

    Image& Image::operator=(Image&& other) noexcept
    {
        if (this == &other)
        {
            return *this;
        }

        Destroy();

        image = other.image;
        allocation = other.allocation;
        view = other.view;
        subresourceViews = std::move(other.subresourceViews);

        extent = other.extent;
        viewType = other.viewType;
        imageType = other.imageType;
        format = other.format;
        samples = other.samples;
        tiling = other.tiling;
        usage = other.usage;
        aspectFlags = other.aspectFlags;
        mipLevels = other.mipLevels;
        arrayLayers = other.arrayLayers;
        bindlessIndex = other.bindlessIndex;
        ownsImage = other.ownsImage;
        memoryUsage = other.memoryUsage;
        layout = other.layout;
        stage = other.stage;
        access = other.access;

        other.image = VK_NULL_HANDLE;
        other.allocation = VK_NULL_HANDLE;
        other.view = VK_NULL_HANDLE;
        other.ownsImage = false;

        return *this;
    }

    Image::~Image()
    {
        Destroy();
    }

    void Image::Destroy() noexcept
    {
        VkDevice device = context.Device();

        for (auto& [key, subView] : subresourceViews)
        {
            if (subView != VK_NULL_HANDLE && device != VK_NULL_HANDLE)
            {
                vkDestroyImageView(device, subView, nullptr);
            }
        }
        subresourceViews.clear();

        if (view != VK_NULL_HANDLE && device != VK_NULL_HANDLE)
        {
            vkDestroyImageView(device, view, nullptr);
            view = VK_NULL_HANDLE;
        }

        if (ownsImage&& image
        !=
        VK_NULL_HANDLE
        )
        {
            if (allocation != VK_NULL_HANDLE)
            {
                vmaDestroyImage(context.Allocator(), image, allocation);
                allocation = VK_NULL_HANDLE;
            }
        }
        image = VK_NULL_HANDLE;
        ownsImage = false;
    }

    VkExtent3D Image::MipExtent(VkExtent3D base, uint32_t mipLevel) noexcept
    {
        return VkExtent3D{
            .width = std::max(1u, base.width >> mipLevel),
            .height = std::max(1u, base.height >> mipLevel),
            .depth = std::max(1u, base.depth >> mipLevel),
        };
    }

    VkDeviceSize Image::BytesPerPixel(VkFormat format) noexcept
    {
        switch (format)
        {
        case VK_FORMAT_R8_UNORM:
        case VK_FORMAT_R8_SNORM:
        case VK_FORMAT_R8_UINT:
        case VK_FORMAT_R8_SINT:
            return 1;
        case VK_FORMAT_R8G8_UNORM:
        case VK_FORMAT_R16_SFLOAT:
        case VK_FORMAT_R16_UINT:
            return 2;
        case VK_FORMAT_R8G8B8A8_UNORM:
        case VK_FORMAT_R8G8B8A8_SRGB:
        case VK_FORMAT_B8G8R8A8_UNORM:
        case VK_FORMAT_B8G8R8A8_SRGB:
        case VK_FORMAT_R16G16_SFLOAT:
        case VK_FORMAT_R32_SFLOAT:
        case VK_FORMAT_R32_UINT:
            return 4;
        case VK_FORMAT_R16G16B16A16_SFLOAT:
        case VK_FORMAT_R32G32_SFLOAT:
            return 8;
        case VK_FORMAT_R32G32B32A32_SFLOAT:
            return 16;
        default:
            return 4;
        }
    }

    void Image::UploadData(VkCommandBuffer cmd,
                           Buffer& staging,
                           const void* data,
                           size_t size,
                           uint32_t mipLevel,
                           uint32_t arrayLayer)
    {
        ENGINE_ASSERT(mipLevel < mipLevels, "mipLevel out of range");
        ENGINE_ASSERT(arrayLayer < arrayLayers, "ArrayLayer out of range");
        ENGINE_VERIFY(data != nullptr && size > 0, "Requires non-null data and non-zero size");
        ENGINE_VERIFY(size <= staging.GetSize(), "Size exceeds staging buffer size");
        ENGINE_VERIFY((usage & VK_IMAGE_USAGE_TRANSFER_DST_BIT) != 0,
                      "Requires VK_IMAGE_USAGE_TRANSFER_DST_BIT on target image");

        staging.UpdateData(data, size, 0);

        VkExtent3D subExtent = MipExtent(extent, mipLevel);
        VkImageSubresourceRange subRange{
            .aspectMask = aspectFlags,
            .baseMipLevel = mipLevel,
            .levelCount = 1,
            .baseArrayLayer = arrayLayer,
            .layerCount = 1,
        };

        VkImageLayout prevLayout = layout;
        VkPipelineStageFlags2 prevStage = (stage != 0) ? stage : VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT;
        VkAccessFlags2 prevAccess = access;

        if (prevLayout != VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL)
        {
            Utils::TransitionLayout(cmd, image, prevLayout, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                    prevStage, prevAccess,
                                    VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                                    subRange);
        }

        VkBufferImageCopy region{
            .bufferOffset = 0,
            .bufferRowLength = 0,
            .bufferImageHeight = 0,
            .imageSubresource = {
                .aspectMask = aspectFlags,
                .mipLevel = mipLevel,
                .baseArrayLayer = arrayLayer,
                .layerCount = 1,
            },
            .imageOffset = {0, 0, 0},
            .imageExtent = subExtent,
        };

        vkCmdCopyBufferToImage(cmd, staging.GetHandle(), image,
                               VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);

        VkImageLayout nextLayout = (usage & VK_IMAGE_USAGE_SAMPLED_BIT)
                                       ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
                                       : VK_IMAGE_LAYOUT_GENERAL;
        VkPipelineStageFlags2 nextStage = (nextLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)
                                              ? VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT
                                              : VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
        VkAccessFlags2 nextAccess = (nextLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)
                                        ? VK_ACCESS_2_SHADER_SAMPLED_READ_BIT
                                        : VK_ACCESS_2_MEMORY_READ_BIT;

        Utils::TransitionLayout(cmd, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, nextLayout,
                                VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                                nextStage, nextAccess,
                                subRange);

        if (mipLevels == 1 && arrayLayers == 1)
        {
            layout = nextLayout;
            stage = nextStage;
            access = nextAccess;
        }
    }

    void Image::GenerateMipmaps(VkCommandBuffer cmd)
    {
        if (mipLevels <= 1)
        {
            return;
        }

        ENGINE_VERIFY((usage & VK_IMAGE_USAGE_TRANSFER_SRC_BIT) != 0 &&
                      (usage & VK_IMAGE_USAGE_TRANSFER_DST_BIT) != 0,
                      "GenerateMipmaps requires TRANSFER_SRC and TRANSFER_DST usage bits");

        VkFormatProperties fmtProps{};
        vkGetPhysicalDeviceFormatProperties(context.PhysicalDevice(), format, &fmtProps);
        ENGINE_VERIFY((fmtProps.optimalTilingFeatures & VK_FORMAT_FEATURE_BLIT_SRC_BIT) != 0 &&
                      (fmtProps.optimalTilingFeatures & VK_FORMAT_FEATURE_BLIT_DST_BIT) != 0,
                      "Image format does not support linear/blit mipmap generation");

        VkFilter blitFilter =
            (fmtProps.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT) != 0
                ? VK_FILTER_LINEAR
                : VK_FILTER_NEAREST;

        VkPipelineStageFlags2 prevStage = (stage != 0) ? stage : VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT;

        VkImageSubresourceRange mip0Range{
            .aspectMask = aspectFlags,
            .baseMipLevel = 0,
            .levelCount = 1,
            .baseArrayLayer = 0,
            .layerCount = arrayLayers,
        };
        Utils::TransitionLayout(cmd, image, layout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                prevStage, access,
                                VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_READ_BIT,
                                mip0Range);

        VkImageSubresourceRange upperMipsRange{
            .aspectMask = aspectFlags,
            .baseMipLevel = 1,
            .levelCount = mipLevels - 1,
            .baseArrayLayer = 0,
            .layerCount = arrayLayers,
        };
        Utils::TransitionLayout(cmd, image, layout, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                prevStage, access,
                                VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                                upperMipsRange);

        for (uint32_t mip = 1; mip < mipLevels; ++mip)
        {
            if (mip > 1)
            {
                VkImageSubresourceRange prevMipRange{
                    .aspectMask = aspectFlags,
                    .baseMipLevel = mip - 1,
                    .levelCount = 1,
                    .baseArrayLayer = 0,
                    .layerCount = arrayLayers,
                };
                Utils::TransitionLayout(cmd, image,
                                        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                        VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                        VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                                        VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_READ_BIT,
                                        prevMipRange);
            }

            VkExtent3D srcExt = MipExtent(extent, mip - 1);
            VkExtent3D dstExt = MipExtent(extent, mip);

            VkImageBlit blitRegion{
                .srcSubresource = {
                    .aspectMask = aspectFlags,
                    .mipLevel = mip - 1,
                    .baseArrayLayer = 0,
                    .layerCount = arrayLayers,
                },
                .srcOffsets = {
                    VkOffset3D{0, 0, 0},
                    VkOffset3D{
                        static_cast<int32_t>(srcExt.width),
                        static_cast<int32_t>(srcExt.height),
                        static_cast<int32_t>(srcExt.depth),
                    },
                },
                .dstSubresource = {
                    .aspectMask = aspectFlags,
                    .mipLevel = mip,
                    .baseArrayLayer = 0,
                    .layerCount = arrayLayers,
                },
                .dstOffsets = {
                    VkOffset3D{0, 0, 0},
                    VkOffset3D{
                        static_cast<int32_t>(dstExt.width),
                        static_cast<int32_t>(dstExt.height),
                        static_cast<int32_t>(dstExt.depth),
                    },
                },
            };

            vkCmdBlitImage(cmd,
                           image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                           image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                           1, &blitRegion,
                           blitFilter);
        }

        VkImageLayout finalLayout = (usage & VK_IMAGE_USAGE_SAMPLED_BIT)
                                        ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
                                        : VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        VkPipelineStageFlags2 finalStage = (finalLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)
                                               ? VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT
                                               : VK_PIPELINE_STAGE_2_BLIT_BIT;
        VkAccessFlags2 finalAccess = (finalLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)
                                         ? VK_ACCESS_2_SHADER_SAMPLED_READ_BIT
                                         : VK_ACCESS_2_TRANSFER_READ_BIT;

        if (finalLayout != VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL)
        {
            VkImageSubresourceRange srcMipsRange{
                .aspectMask = aspectFlags,
                .baseMipLevel = 0,
                .levelCount = mipLevels - 1,
                .baseArrayLayer = 0,
                .layerCount = arrayLayers,
            };
            Utils::TransitionLayout(cmd, image,
                                    VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, finalLayout,
                                    VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_READ_BIT,
                                    finalStage, finalAccess,
                                    srcMipsRange);
        }

        VkImageSubresourceRange lastMipRange{
            .aspectMask = aspectFlags,
            .baseMipLevel = mipLevels - 1,
            .levelCount = 1,
            .baseArrayLayer = 0,
            .layerCount = arrayLayers,
        };
        Utils::TransitionLayout(cmd, image,
                                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, finalLayout,
                                VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                                finalStage, finalAccess,
                                lastMipRange);

        layout = finalLayout;
        stage = finalStage;
        access = finalAccess;
    }

    void Image::BlitTo(VkCommandBuffer cmd, Image& dst, VkFilter filter)
    {
        ENGINE_VERIFY((usage & VK_IMAGE_USAGE_TRANSFER_SRC_BIT) != 0,
                      "BlitTo requires VK_IMAGE_USAGE_TRANSFER_SRC_BIT on source image");
        ENGINE_VERIFY((dst.usage & VK_IMAGE_USAGE_TRANSFER_DST_BIT) != 0,
                      "BlitTo requires VK_IMAGE_USAGE_TRANSFER_DST_BIT on destination image");

        VkImageSubresourceRange srcRange{
            .aspectMask = aspectFlags,
            .baseMipLevel = 0,
            .levelCount = 1,
            .baseArrayLayer = 0,
            .layerCount = std::min(arrayLayers, dst.arrayLayers),
        };
        VkImageSubresourceRange dstRange{
            .aspectMask = dst.aspectFlags,
            .baseMipLevel = 0,
            .levelCount = 1,
            .baseArrayLayer = 0,
            .layerCount = std::min(arrayLayers, dst.arrayLayers),
        };

        VkImageLayout prevSrcLayout = layout;
        VkImageLayout prevDstLayout = dst.layout;

        if (prevSrcLayout != VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL)
        {
            Utils::TransitionLayout(cmd, image, prevSrcLayout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                    (stage != 0) ? stage : VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT, access,
                                    VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_READ_BIT,
                                    srcRange);
        }
        if (prevDstLayout != VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL)
        {
            Utils::TransitionLayout(cmd, dst.image, prevDstLayout, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                    (dst.stage != 0) ? dst.stage : VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT, dst.access,
                                    VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                                    dstRange);
        }

        VkImageBlit region{};
        region.srcSubresource = {
            .aspectMask = aspectFlags,
            .mipLevel = 0,
            .baseArrayLayer = 0,
            .layerCount = srcRange.layerCount,
        };
        region.srcOffsets[0] = {0, 0, 0};
        region.srcOffsets[1] = {
            static_cast<int32_t>(extent.width),
            static_cast<int32_t>(extent.height),
            static_cast<int32_t>(extent.depth),
        };
        region.dstSubresource = {
            .aspectMask = dst.aspectFlags,
            .mipLevel = 0,
            .baseArrayLayer = 0,
            .layerCount = dstRange.layerCount,
        };
        region.dstOffsets[0] = {0, 0, 0};
        region.dstOffsets[1] = {
            static_cast<int32_t>(dst.extent.width),
            static_cast<int32_t>(dst.extent.height),
            static_cast<int32_t>(dst.extent.depth),
        };


        vkCmdBlitImage(cmd,
                       image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                       dst.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                       1, &region,
                       filter);

        if (prevSrcLayout != VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL && mipLevels == 1)
        {
            Utils::TransitionLayout(cmd, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, prevSrcLayout,
                                    VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_READ_BIT,
                                    (stage != 0) ? stage : VK_PIPELINE_STAGE_2_BOTTOM_OF_PIPE_BIT, access,
                                    srcRange);
            layout = prevSrcLayout;
        }
        else if (mipLevels == 1)
        {
            layout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
            stage = VK_PIPELINE_STAGE_2_BLIT_BIT;
            access = VK_ACCESS_2_TRANSFER_READ_BIT;
        }

        if (dst.mipLevels == 1)
        {
            dst.layout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            dst.stage = VK_PIPELINE_STAGE_2_BLIT_BIT;
            dst.access = VK_ACCESS_2_TRANSFER_WRITE_BIT;
        }
    }

    void Image::CopyToBuffer(VkCommandBuffer cmd, Buffer& dstBuffer)
    {
        ENGINE_VERIFY((usage & VK_IMAGE_USAGE_TRANSFER_SRC_BIT) != 0,
                      "CopyToBuffer requires VK_IMAGE_USAGE_TRANSFER_SRC_BIT on source image");

        VkDeviceSize expectedBytes =
            static_cast<VkDeviceSize>(extent.width) *
            static_cast<VkDeviceSize>(extent.height) *
            static_cast<VkDeviceSize>(extent.depth) *
            arrayLayers *
            BytesPerPixel(format);
        ENGINE_VERIFY(dstBuffer.GetSize() >= expectedBytes,
                      "CopyToBuffer destination buffer too small (have={}, need={})",
                      dstBuffer.GetSize(), expectedBytes);

        VkImageSubresourceRange fullRange{};
        fullRange.aspectMask = aspectFlags;
        fullRange.baseMipLevel = 0;
        fullRange.levelCount = 1;
        fullRange.baseArrayLayer = 0;
        fullRange.layerCount = arrayLayers;

        VkImageLayout prevLayout = layout;
        if (prevLayout != VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL)
        {
            Utils::TransitionLayout(cmd, image, prevLayout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                    (stage != 0) ? stage : VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT, access,
                                    VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT,
                                    fullRange);
        }

        VkBufferImageCopy region{};
        region.bufferOffset = 0;
        region.bufferRowLength = 0;
        region.bufferImageHeight = 0;
        region.imageSubresource = {
            .aspectMask = aspectFlags,
            .mipLevel = 0,
            .baseArrayLayer = 0,
            .layerCount = arrayLayers
        };
        region.imageOffset = {0, 0, 0};
        region.imageExtent = extent;

        vkCmdCopyImageToBuffer(cmd, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                               dstBuffer.GetHandle(), 1, &region);

        if (prevLayout != VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL && mipLevels == 1)
        {
            Utils::TransitionLayout(cmd, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, prevLayout,
                                    VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT,
                                    (stage != 0) ? stage : VK_PIPELINE_STAGE_2_BOTTOM_OF_PIPE_BIT, access,
                                    fullRange);
            layout = prevLayout;
        }
        else if (mipLevels == 1)
        {
            layout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
            stage = VK_PIPELINE_STAGE_2_COPY_BIT;
            access = VK_ACCESS_2_TRANSFER_READ_BIT;
        }
    }

    VkImageView Image::GetSubresourceView(uint32_t baseMip, uint32_t mipCount, uint32_t baseLayer, uint32_t layerCount)
    {
        ENGINE_ASSERT(baseMip + mipCount <= mipLevels, "Subresource mip range out of bounds");
        ENGINE_ASSERT(baseLayer + layerCount <= arrayLayers, "Subresource layer range out of bounds");

        if (baseMip == 0 && mipCount == mipLevels && baseLayer == 0 && layerCount == arrayLayers)
        {
            return view;
        }

        uint64_t key = (static_cast<uint64_t>(baseMip) << 48) |
            (static_cast<uint64_t>(mipCount) << 32) |
            (static_cast<uint64_t>(baseLayer) << 16) |
            (static_cast<uint64_t>(layerCount));

        if (auto it = subresourceViews.find(key); it != subresourceViews.end())
        {
            return it->second;
        }

        VkImageViewType subViewType = viewType;
        if (layerCount == 1 && (viewType == VK_IMAGE_VIEW_TYPE_2D_ARRAY ||
            viewType == VK_IMAGE_VIEW_TYPE_CUBE ||
            viewType == VK_IMAGE_VIEW_TYPE_CUBE_ARRAY))
        {
            subViewType = VK_IMAGE_VIEW_TYPE_2D;
        }
        else if (viewType == VK_IMAGE_VIEW_TYPE_CUBE && layerCount == 6 && (baseLayer % 6) == 0)
        {
            subViewType = VK_IMAGE_VIEW_TYPE_CUBE;
        }
        else if (layerCount > 1 && (viewType == VK_IMAGE_VIEW_TYPE_CUBE ||
            viewType == VK_IMAGE_VIEW_TYPE_CUBE_ARRAY))
        {
            subViewType = (layerCount % 6 == 0 && viewType == VK_IMAGE_VIEW_TYPE_CUBE_ARRAY)
                              ? VK_IMAGE_VIEW_TYPE_CUBE_ARRAY
                              : VK_IMAGE_VIEW_TYPE_2D_ARRAY;
        }

        VkImageViewCreateInfo viewInfo{
            .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            .image = image,
            .viewType = subViewType,
            .format = format,
            .subresourceRange = {
                .aspectMask = aspectFlags,
                .baseMipLevel = baseMip,
                .levelCount = mipCount,
                .baseArrayLayer = baseLayer,
                .layerCount = layerCount
            }
        };

        VkImageView subView = VK_NULL_HANDLE;
        VkResult res = vkCreateImageView(context.Device(), &viewInfo, nullptr, &subView);
        ENGINE_VERIFY(res == VK_SUCCESS, "Failed to create subresource image view");

        subresourceViews.emplace(key, subView);
        return subView;
    }

    VkDescriptorImageInfo Image::GetDescriptorInfo(VkSampler sampler, VkImageLayout layout) const
    {
        VkDescriptorImageInfo info{};
        info.imageLayout = layout;
        info.imageView = view;
        info.sampler = sampler;

        return info;
    }

    VkRenderingAttachmentInfo Image::GetAttachmentInfo(VkAttachmentLoadOp loadOp, VkAttachmentStoreOp storeOp,
                                                       VkClearValue clearValue) const
    {
        VkRenderingAttachmentInfo info{};
        info.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        info.imageLayout = layout;
        info.imageView = view;
        info.clearValue = clearValue;
        info.loadOp = loadOp;
        info.storeOp = storeOp;

        info.resolveImageLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        info.resolveImageView = VK_NULL_HANDLE;
        info.resolveMode = VK_RESOLVE_MODE_NONE;

        info.pNext = nullptr;

        return info;
    }

    VkRenderingAttachmentInfo Image::GetResolveAttachmentInfo(const Image& resolveTarget, VkAttachmentLoadOp loadOp,
                                                              VkAttachmentStoreOp storeOp,
                                                              VkResolveModeFlagBits resolveMode,
                                                              VkClearValue clearValue) const
    {
        VkRenderingAttachmentInfo info{};
        info.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        info.imageLayout = layout;
        info.imageView = view;
        info.clearValue = clearValue;
        info.loadOp = loadOp;
        info.storeOp = storeOp;

        info.resolveImageLayout = resolveTarget.GetLayout();
        info.resolveImageView = resolveTarget.view;
        info.resolveMode = resolveMode;

        info.pNext = nullptr;

        return info;
    }
}