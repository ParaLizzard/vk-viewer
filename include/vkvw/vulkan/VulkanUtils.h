// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// VulkanUtils.h
// Vulkan utility library

#pragma once

#include <span>
#include <vulkan/vulkan.h>

namespace vkvw::Utils
{
    inline constexpr VkImageSubresourceRange AllSubresources{
        .aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT,
        .baseMipLevel   = 0,
        .levelCount     = VK_REMAINING_MIP_LEVELS,
        .baseArrayLayer = 0,
        .layerCount     = VK_REMAINING_ARRAY_LAYERS,
    };

    struct ImageBarrierInfo
    {
        VkImage image = VK_NULL_HANDLE;
        VkImageLayout oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        VkImageLayout newLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        VkPipelineStageFlags2 srcStage = VK_PIPELINE_STAGE_2_NONE;
        VkAccessFlags2 srcAccess = VK_ACCESS_2_NONE;
        VkPipelineStageFlags2 dstStage = VK_PIPELINE_STAGE_2_NONE;
        VkAccessFlags2 dstAccess = VK_ACCESS_2_NONE;
        VkImageSubresourceRange range = AllSubresources;
        uint32_t srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        uint32_t dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    };

    struct BufferBarrierInfo
    {
        VkBuffer buffer = VK_NULL_HANDLE;
        VkDeviceSize offset = 0;
        VkDeviceSize size = VK_WHOLE_SIZE;
        VkPipelineStageFlags2 srcStage = VK_PIPELINE_STAGE_2_NONE;
        VkAccessFlags2 srcAccess = VK_ACCESS_2_NONE;
        VkPipelineStageFlags2 dstStage = VK_PIPELINE_STAGE_2_NONE;
        VkAccessFlags2 dstAccess = VK_ACCESS_2_NONE;
        uint32_t srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        uint32_t dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    };

    struct MemoryBarrierInfo
    {
        VkPipelineStageFlags2 srcStage  = VK_PIPELINE_STAGE_2_NONE;
        VkAccessFlags2        srcAccess = VK_ACCESS_2_NONE;
        VkPipelineStageFlags2 dstStage  = VK_PIPELINE_STAGE_2_NONE;
        VkAccessFlags2        dstAccess = VK_ACCESS_2_NONE;
    };

    /**
     * @brief Transitions a Vulkan image layout
     */
    void TransitionLayout(VkCommandBuffer cmd,
                          VkImage image,
                          VkImageLayout oldLayout,
                          VkImageLayout newLayout,
                          VkPipelineStageFlags2 srcStage,
                          VkAccessFlags2 srcAccess,
                          VkPipelineStageFlags2 dstStage,
                          VkAccessFlags2 dstAccess,
                          VkImageSubresourceRange range = AllSubresources);

    /**
     * @brief Records pipeline barrier for global memory, buffer, and image barriers
     */
    void InsertBarrier(VkCommandBuffer cmd,
                       std::span<const MemoryBarrierInfo> memoryBarriers = {},
                       std::span<const BufferBarrierInfo> bufferBarriers = {},
                       std::span<const ImageBarrierInfo> imageBarriers = {});

    /**
     * @brief Overload for single image barrier
     */
    void InsertBarrier(VkCommandBuffer cmd, const ImageBarrierInfo &barrier);

    /**
     * @brief Overload for single buffer barrier
     */
    void InsertBarrier(VkCommandBuffer cmd, const BufferBarrierInfo &barrier);

    /**
     * @brief Overload for single global memory barrier
     */
    void InsertBarrier(VkCommandBuffer cmd, const MemoryBarrierInfo &barrier);
}