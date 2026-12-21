// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// CommandEncoder.h
// Wraps all commands for dynamic passes

#pragma once
#include <vulkan/vulkan_core.h>
#include <span>
#include "VulkanPipeline.h"

namespace vkvw
{
    enum class LoadOp
    {
        Load = VK_ATTACHMENT_LOAD_OP_LOAD, Clear = VK_ATTACHMENT_LOAD_OP_CLEAR,
        DontCare = VK_ATTACHMENT_LOAD_OP_DONT_CARE
    };

    enum class StoreOp { Store = VK_ATTACHMENT_STORE_OP_STORE, DontCare = VK_ATTACHMENT_STORE_OP_DONT_CARE };

    struct ColorAttachment
    {
        VkImageView view = VK_NULL_HANDLE;
        VkImageLayout layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        LoadOp loadOp = LoadOp::Clear;
        StoreOp storeOp = StoreOp::Store;
        VkClearColorValue clearValue = { { 0.0f, 0.0f, 0.0f, 1.0f } };
    };

    struct DepthAttachment
    {
        VkImageView view = VK_NULL_HANDLE;
        VkImageLayout layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        LoadOp loadOp = LoadOp::Clear;
        StoreOp storeOp = StoreOp::DontCare;
        VkClearDepthStencilValue clearValue = { 1.0f, 0 };
    };

    class ICommandEncoder
    {
    public:
        virtual ~ICommandEncoder() = default;

        // Render pass
        virtual void BeginRendering(
            VkExtent2D extent,
            std::span<const ColorAttachment> colorAttachments,
            const DepthAttachment* depthAttachment) = 0;
        virtual void EndRendering() = 0;

        // Dynamic viewport & scissor
        virtual void SetViewport(float x, float y, float width, float height, float minDepth, float maxDepth) = 0;
        virtual void SetScissor(int32_t x, int32_t y, uint32_t width, uint32_t height) = 0;

        // Pipeline & resource binding
        virtual void BindPipeline(const Pipeline& pipeline) = 0;
        virtual void BindVertexBuffers(uint32_t firstBinding, std::span<const VkBuffer> buffers,
                                       std::span<const VkDeviceSize> offsets) = 0;
        virtual void BindIndexBuffer(VkBuffer buffer, VkDeviceSize offset, VkIndexType indexType) = 0;
        virtual void PushConstantsRaw(VkPipelineLayout layout, VkShaderStageFlags stageFlags, uint32_t offset,
                                      uint32_t size, const void* data) = 0;

        // Draw & Compute
        virtual void Draw(uint32_t vertexCount, uint32_t instanceCount, uint32_t firstVertex,
                          uint32_t firstInstance) = 0;
        virtual void DrawIndexed(uint32_t indexCount, uint32_t instanceCount, uint32_t firstIndex, int32_t vertexOffset,
                                 uint32_t firstInstance) = 0;
        virtual void DrawIndirect(VkBuffer buffer, VkDeviceSize offset, uint32_t drawCount, uint32_t stride) = 0;
        virtual void DrawIndexedIndirect(VkBuffer buffer, VkDeviceSize offset, uint32_t drawCount, uint32_t stride) = 0;
        virtual void DrawIndexedIndirectCount(VkBuffer buffer, VkDeviceSize offset, VkBuffer countBuffer,
                                              VkDeviceSize countOffset, uint32_t maxDrawCount, uint32_t stride) = 0;
        virtual void Dispatch(uint32_t groupCountX, uint32_t groupCountY, uint32_t groupCountZ) = 0;

        // Synchronization
        virtual void ImageBarrier(VkImage image, VkImageLayout oldLayout, VkImageLayout newLayout,
                                  VkPipelineStageFlags2 srcStage, VkAccessFlags2 srcAccess,
                                  VkPipelineStageFlags2 dstStage, VkAccessFlags2 dstAccess,
                                  VkImageAspectFlags aspectMask) = 0;
        virtual void BufferBarrier(VkBuffer buffer,
                                   VkPipelineStageFlags2 srcStage, VkAccessFlags2 srcAccess,
                                   VkPipelineStageFlags2 dstStage, VkAccessFlags2 dstAccess,
                                   VkDeviceSize offset, VkDeviceSize size) = 0;

        // Debug markers
        virtual void BeginDebugLabel(std::string_view label, const float color[4]) = 0;
        virtual void EndDebugLabel() = 0;

        template <typename T>
            requires std::is_trivially_copyable_v<T>
        void PushConstants(VkPipelineLayout layout, VkShaderStageFlags stageFlags, const T& data, uint32_t offset = 0)
        {
            PushConstantsRaw(layout, stageFlags, offset, sizeof(T), &data);
        }
    };
}
