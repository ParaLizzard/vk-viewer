// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// VulkanImage.h
// Vulkan Image abstraction

#pragma once

#include <vulkan/vulkan.h>
#include <unordered_map>
#include <vma/vk_mem_alloc.h>
#include "Context.h"
#include "VulkanBuffer.h"

namespace vkvw
{
    struct ImageDesc
    {
        VkExtent3D extent{};
        VkImageViewType viewType{};
        VkImageType imageType{};
        VkFormat format = VK_FORMAT_UNDEFINED;
        VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
        VkPipelineStageFlags2 stage = VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT;
        VkImageAspectFlags aspectFlags = 0;
        VkAccessFlags2 access = 0;
        uint32_t mipLevels = 1;
        uint32_t arrayLayers = 1;
        VkImageCreateFlags flags = 0;
        VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
        VkImageTiling tiling = VK_IMAGE_TILING_OPTIMAL;
        VkImageUsageFlags usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        VmaMemoryUsage memoryUsage = VMA_MEMORY_USAGE_AUTO;
    };

    class Image
    {
    public:
        Image(Context& context, const ImageDesc& desc);
        Image(Context& context, VkImage swapchainImage, VkFormat vulkanFormat, VkExtent2D vulkanExtent);

        ~Image();

        // Non-copyable,but movable
        Image(const Image&) = delete;
        Image& operator=(const Image&) = delete;
        Image(Image&& other) noexcept;
        Image& operator=(Image&& other) noexcept;

        void Destroy() noexcept;

        /**
         *  @brief Uploads host memory to this image via a staging buffer
         *
         *  @param cmd Command buffer to record commands to
         *  @param staging Host-writable staging buffer
         *  @param data Pointer to source pixel data
         *  @param size Number of bytes to upload
         *  @param mipLevel Target mipmap level index
         *  @param arrayLayer Target array layer or cubemap face index
         *
         *  @warning Caller must ensure staging is not overwritten while cmd is still executing on the GPU.
         */
        void UploadData(VkCommandBuffer cmd,
                        Buffer& staging,
                        const void* data,
                        size_t size,
                        uint32_t mipLevel = 0,
                        uint32_t arrayLayer = 0);

        /**
         *  @brief Generates the full mipmap chain
         *
         *  @param cmd Command buffer to record commands to
         */
        void GenerateMipmaps(VkCommandBuffer cmd);

        /**
         *  @brief Blits this image into a destination
         *
         *  @param cmd Command buffer to record commands to
         *  @param dst Image receiving the blitted contents
         *  @param filter Texture filtering mode
         */
        void BlitTo(VkCommandBuffer cmd,
                    Image& dst,
                    VkFilter filter = VK_FILTER_LINEAR);

        /**
         *  @brief Copies image contents into a destination buffer
         *
         *  @param cmd Command buffer to record commands to
         *  @param dstBuffer Destination buffer
         */
        void CopyToBuffer(VkCommandBuffer cmd, Buffer& dstBuffer);

        VkImageView GetSubresourceView(
            uint32_t baseMip,
            uint32_t mipCount,
            uint32_t baseLayer,
            uint32_t layerCount);

        VkDescriptorImageInfo GetDescriptorInfo(
            VkSampler sampler,
            VkImageLayout layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) const;

        VkRenderingAttachmentInfo GetAttachmentInfo(
            VkAttachmentLoadOp loadOp,
            VkAttachmentStoreOp storeOp,
            VkClearValue clearValue = {}) const;

        VkRenderingAttachmentInfo GetResolveAttachmentInfo(
            const Image& resolveTarget,
            VkAttachmentLoadOp loadOp,
            VkAttachmentStoreOp storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
            VkResolveModeFlagBits resolveMode = VK_RESOLVE_MODE_AVERAGE_BIT,
            VkClearValue clearValue = {}) const;


        // Getters and setters
        void SetBindlessIndex(uint32_t index) { bindlessIndex = index; }
        VkImage GetHandle() const { return image; }
        VkImageView GetView() const { return view; }

        VkImageView GetMipView(uint32_t mipLevel)
        {
            return GetSubresourceView(mipLevel, 1, 0, arrayLayers);
        }

        VkImageViewType GetViewType() const { return viewType; }
        uint32_t GetBindlessIndex() const { return bindlessIndex; }
        VkExtent3D GetExtent() const { return extent; }
        VkFormat GetFormat() const { return format; }
        VkImageLayout GetLayout() const { return layout; }
        uint32_t GetMipLevels() const { return mipLevels; }
        VkDeviceSize GetSize() const {return allocationInfo.size;}

    private:
        VkExtent3D MipExtent(VkExtent3D base, uint32_t mipLevel) noexcept;
        VkDeviceSize BytesPerPixel(VkFormat format) noexcept;

        Context& context;
        VkImage image = VK_NULL_HANDLE;
        VmaAllocation allocation = VK_NULL_HANDLE;
        VkImageView view = VK_NULL_HANDLE;
        std::unordered_map<uint64_t, VkImageView> subresourceViews;

        VkExtent3D extent{};
        VkImageViewType viewType{};
        VkImageType imageType{};
        VkFormat format = VK_FORMAT_UNDEFINED;
        VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
        VkImageTiling tiling = VK_IMAGE_TILING_OPTIMAL;
        VkImageUsageFlags usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        VkImageAspectFlags aspectFlags = 0;
        uint32_t mipLevels = 1;
        uint32_t arrayLayers = 1;
        uint32_t bindlessIndex = 0;
        VkImageCreateFlags flags = 0;

        VmaAllocationInfo allocationInfo = {};

        //ImageDesc imageDesc{};

        bool ownsImage = true;

        VmaMemoryUsage memoryUsage = VMA_MEMORY_USAGE_AUTO;

        VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
        VkPipelineStageFlags2 stage = VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT;
        VkAccessFlags2 access = 0;
    };
}