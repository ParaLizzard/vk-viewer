// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// VulkanCommandEncoder.h
// Command encoder for Vulkan


#pragma once

#include <vulkan/vulkan.h>
#include "vkvw/vulkan/CommandEncoder.h"

namespace vkvw
{

    class Context;
    class BindlessManager;

    class VulkanCommandEncoder final : public ICommandEncoder
    {
    public:
        VulkanCommandEncoder(Context& context, BindlessManager& bindless);
        ~VulkanCommandEncoder() override = default;

        void SetCommandBuffer(VkCommandBuffer commandBuffer) noexcept
        {
            cmd = commandBuffer;
            boundPipeline = VK_NULL_HANDLE;
            boundBindPoint = VK_PIPELINE_BIND_POINT_MAX_ENUM;
        }

        ENGINE_NODISCARD VkCommandBuffer GetCommandBuffer() const noexcept { return cmd; }

        // Render pass
        void BeginRendering(VkExtent2D extent,
                            std::span<const ColorAttachment> colorAttachments,
                            const DepthAttachment* depthAttachment) override;
        void EndRendering() override;

        // Dynamic state
        void SetViewport(float x, float y, float width, float height, float minDepth, float maxDepth) override;
        void SetScissor(int32_t x, int32_t y, uint32_t width, uint32_t height) override;

        // Pipeline & bindings
        void BindPipeline(const Pipeline& pipeline) override;
        void BindVertexBuffers(uint32_t firstBinding, std::span<const VkBuffer> buffers,
                               std::span<const VkDeviceSize> offsets) override;
        void BindIndexBuffer(VkBuffer buffer, VkDeviceSize offset, VkIndexType indexType) override;
        void PushConstantsRaw(VkPipelineLayout layout, VkShaderStageFlags stageFlags, uint32_t offset, uint32_t size,
                              const void* data) override;

        // Draw & Compute
        void Draw(uint32_t vertexCount, uint32_t instanceCount, uint32_t firstVertex, uint32_t firstInstance) override;
        void DrawIndexed(uint32_t indexCount, uint32_t instanceCount, uint32_t firstIndex, int32_t vertexOffset,
                         uint32_t firstInstance) override;
        void DrawIndirect(VkBuffer buffer, VkDeviceSize offset, uint32_t drawCount, uint32_t stride) override;
        void DrawIndexedIndirect(VkBuffer buffer, VkDeviceSize offset, uint32_t drawCount, uint32_t stride) override;
        void DrawIndexedIndirectCount(VkBuffer buffer, VkDeviceSize offset, VkBuffer countBuffer,
                                      VkDeviceSize countOffset, uint32_t maxDrawCount, uint32_t stride) override;
        void Dispatch(uint32_t groupCountX, uint32_t groupCountY, uint32_t groupCountZ) override;

        // Synchronization
        void ImageBarrier(VkImage image, VkImageLayout oldLayout, VkImageLayout newLayout,
                          VkPipelineStageFlags2 srcStage, VkAccessFlags2 srcAccess,
                          VkPipelineStageFlags2 dstStage, VkAccessFlags2 dstAccess,
                          VkImageAspectFlags aspectMask) override;
        void BufferBarrier(VkBuffer buffer,
                           VkPipelineStageFlags2 srcStage, VkAccessFlags2 srcAccess,
                           VkPipelineStageFlags2 dstStage, VkAccessFlags2 dstAccess,
                           VkDeviceSize offset, VkDeviceSize size) override;

        // Debug markers
        void BeginDebugLabel(std::string_view label, const float color[4]) override;
        void EndDebugLabel() override;

    private:
        Context& context;
        BindlessManager& bindless;
        VkCommandBuffer cmd = VK_NULL_HANDLE;

        // Redundant-bind tracking within the current command buffer
        VkPipeline boundPipeline = VK_NULL_HANDLE;
        VkPipelineBindPoint boundBindPoint = VK_PIPELINE_BIND_POINT_MAX_ENUM;
    };
}
