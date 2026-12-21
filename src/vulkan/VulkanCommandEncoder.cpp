// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// VulkanCommandEncoder.cpp

#include "vkvw/vulkan/VulkanCommandEncoder.h"
#include "vkvw/vulkan/VulkanUtils.h"
#include "vkvw/core/Assert.h"

namespace vkvw
{
    VulkanCommandEncoder::VulkanCommandEncoder(Context& context, BindlessManager& bindless)
        : context(context),
          bindless(bindless)
    {

    }

    void VulkanCommandEncoder::BeginRendering(
        VkExtent2D extent,
        std::span<const ColorAttachment> colorAttachments,
        const DepthAttachment* depthAttachment)
    {
        constexpr uint32_t MAX_COLOR_ATTACHMENTS = 8;
        ENGINE_ASSERT(colorAttachments.size() <= MAX_COLOR_ATTACHMENTS &&
                      colorAttachments.size() <= context.GetCapabilities().maxColorAttachments,
                      "Too many color attachments (count={}, max={})",
                      colorAttachments.size(),
                      std::min(MAX_COLOR_ATTACHMENTS, context.GetCapabilities().maxColorAttachments));

        std::array<VkRenderingAttachmentInfo, MAX_COLOR_ATTACHMENTS> colorRenderAttachments{};
        for (size_t i = 0; i < colorAttachments.size(); ++i) {
            const auto& color = colorAttachments[i];
            colorRenderAttachments[i].sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
            colorRenderAttachments[i].imageView = color.view;
            colorRenderAttachments[i].imageLayout = color.layout;
            colorRenderAttachments[i].loadOp = static_cast<VkAttachmentLoadOp>(color.loadOp);
            colorRenderAttachments[i].storeOp = static_cast<VkAttachmentStoreOp>(color.storeOp);
            colorRenderAttachments[i].clearValue.color = color.clearValue;
        }

        VkRenderingAttachmentInfo depthInfo{};
        if (depthAttachment != nullptr) {
            depthInfo.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
            depthInfo.imageView = depthAttachment->view;
            depthInfo.imageLayout = depthAttachment->layout;
            depthInfo.loadOp = static_cast<VkAttachmentLoadOp>(depthAttachment->loadOp);
            depthInfo.storeOp = static_cast<VkAttachmentStoreOp>(depthAttachment->storeOp);
            depthInfo.clearValue.depthStencil = depthAttachment->clearValue;
        }

        VkRenderingInfo renderInfo{};
        renderInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
        renderInfo.renderArea = VkRect2D{ { 0, 0 }, extent };
        renderInfo.layerCount = 1;
        renderInfo.viewMask = 0;
        renderInfo.colorAttachmentCount = static_cast<uint32_t>(colorAttachments.size());
        renderInfo.pColorAttachments = colorAttachments.empty() ? nullptr : colorRenderAttachments.data();
        renderInfo.pDepthAttachment = (depthAttachment != nullptr) ? &depthInfo : nullptr;

        vkCmdBeginRendering(cmd, &renderInfo);
    }

    void VulkanCommandEncoder::EndRendering()
    {
        vkCmdEndRendering(cmd);
    }

    void VulkanCommandEncoder::SetViewport(float x, float y, float width, float height, float minDepth, float maxDepth)
    {
        VkViewport viewport{};
        viewport.x = x;
        viewport.y = y;
        viewport.width = width;
        viewport.height = height;
        viewport.minDepth = minDepth;
        viewport.maxDepth = maxDepth;

        vkCmdSetViewport(cmd, 0, 1, &viewport);
    }

    void VulkanCommandEncoder::SetScissor(int32_t x, int32_t y, uint32_t width, uint32_t height)
    {
        VkRect2D scissor{};
        scissor.offset.x = x;
        scissor.offset.y = y;
        scissor.extent.width = width;
        scissor.extent.height = height;

        vkCmdSetScissor(cmd, 0, 1, &scissor);
    }

    void VulkanCommandEncoder::BindPipeline(const Pipeline& pipeline)
    {
        vkCmdBindPipeline(cmd, pipeline.GetBindPoint(), pipeline.GetPipeline());
    }

    void VulkanCommandEncoder::BindVertexBuffers(uint32_t firstBinding, std::span<const VkBuffer> buffers,
                                                 std::span<const VkDeviceSize> offsets)
    {
        vkCmdBindVertexBuffers(cmd, firstBinding, buffers.size(), buffers.data(), offsets.data());
    }

    void VulkanCommandEncoder::BindIndexBuffer(VkBuffer buffer, VkDeviceSize offset, VkIndexType indexType)
    {
        vkCmdBindIndexBuffer(cmd, buffer, offset, indexType);
    }

    void VulkanCommandEncoder::PushConstantsRaw(VkPipelineLayout layout, VkShaderStageFlags stageFlags, uint32_t offset,
                                                uint32_t size, const void* data)
    {
        vkCmdPushConstants(cmd, layout, stageFlags, offset, size, data);
    }

    void VulkanCommandEncoder::Draw(uint32_t vertexCount, uint32_t instanceCount, uint32_t firstVertex,
                                    uint32_t firstInstance)
    {
        vkCmdDraw(cmd, vertexCount, instanceCount, firstVertex, firstInstance);
    }

    void VulkanCommandEncoder::DrawIndexed(uint32_t indexCount, uint32_t instanceCount, uint32_t firstIndex,
                                           int32_t vertexOffset, uint32_t firstInstance)
    {
        vkCmdDrawIndexed(cmd, indexCount, instanceCount, firstIndex, vertexOffset, firstInstance);
    }

    void VulkanCommandEncoder::DrawIndirect(VkBuffer buffer, VkDeviceSize offset, uint32_t drawCount, uint32_t stride)
    {
        vkCmdDrawIndirect(cmd, buffer, offset, drawCount, stride);
    }

    void VulkanCommandEncoder::DrawIndexedIndirect(VkBuffer buffer, VkDeviceSize offset, uint32_t drawCount,
                                                   uint32_t stride)
    {
        vkCmdDrawIndexedIndirect(cmd, buffer, offset, drawCount, stride);
    }

    void VulkanCommandEncoder::DrawIndexedIndirectCount(VkBuffer buffer, VkDeviceSize offset, VkBuffer countBuffer,
                                                        VkDeviceSize countOffset, uint32_t maxDrawCount,
                                                        uint32_t stride)
    {
        vkCmdDrawIndexedIndirectCount(cmd, buffer, offset, countBuffer, countOffset, maxDrawCount, stride);
    }

    void VulkanCommandEncoder::Dispatch(uint32_t groupCountX, uint32_t groupCountY, uint32_t groupCountZ)
    {
        vkCmdDispatch(cmd, groupCountX, groupCountY, groupCountZ);
    }

    void VulkanCommandEncoder::ImageBarrier(
        VkImage image,
        VkImageLayout oldLayout,
        VkImageLayout newLayout,
        VkPipelineStageFlags2 srcStage,
        VkAccessFlags2 srcAccess,
        VkPipelineStageFlags2 dstStage,
        VkAccessFlags2 dstAccess,
        VkImageAspectFlags aspectMask)
    {
        VkImageSubresourceRange range{
            .aspectMask = aspectMask,
            .baseMipLevel = 0,
            .levelCount = VK_REMAINING_MIP_LEVELS,
            .baseArrayLayer = 0,
            .layerCount = VK_REMAINING_ARRAY_LAYERS
        };

        Utils::TransitionLayout(cmd, image, oldLayout, newLayout, srcStage, srcAccess, dstStage, dstAccess, range);
    }

    void VulkanCommandEncoder::BufferBarrier(
        VkBuffer buffer,
        VkPipelineStageFlags2 srcStage,
        VkAccessFlags2 srcAccess,
        VkPipelineStageFlags2 dstStage,
        VkAccessFlags2 dstAccess,
        VkDeviceSize offset,
        VkDeviceSize size)
    {
        Utils::BufferBarrierInfo barrier{};
        barrier.buffer = buffer;
        barrier.srcStage = srcStage;
        barrier.srcAccess = srcAccess;
        barrier.dstStage = dstStage;
        barrier.dstAccess = dstAccess;
        barrier.offset = offset;
        barrier.size = size;

        Utils::InsertBarrier(cmd, barrier);
    }

    void VulkanCommandEncoder::BeginDebugLabel(std::string_view label, const float color[4])
    {
        const auto& ext = context.GetExtensionFunctions();
        if (!ext.pfnCmdBeginLabel) return;

        char nameBuf[128]{};
        const size_t copyLen = std::min(label.size(), sizeof(nameBuf) - 1);
        std::memcpy(nameBuf, label.data(), copyLen);

        VkDebugUtilsLabelEXT labelInfo{};
        labelInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT;
        labelInfo.pLabelName = nameBuf;
        if (color != nullptr) {
            std::memcpy(labelInfo.color, color, sizeof(float) * 4);
        } else {
            labelInfo.color[0] = 0.2f;
            labelInfo.color[1] = 0.6f;
            labelInfo.color[2] = 1.0f;
            labelInfo.color[3] = 1.0f;
        }

        ext.pfnCmdBeginLabel(cmd, &labelInfo);
    }

    void VulkanCommandEncoder::EndDebugLabel()
    {
        const auto& ext = context.GetExtensionFunctions();
        if (ext.pfnCmdEndLabel) {
            ext.pfnCmdEndLabel(cmd);
        }
    }
}
