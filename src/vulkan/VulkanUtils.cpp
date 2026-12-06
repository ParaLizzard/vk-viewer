// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// VulkanUtils.cpp

#include "../../include/vkvw/vulkan/VulkanUtils.h"
#include <vector>

namespace vkvw::Utils
{
    void TransitionLayout(VkCommandBuffer cmd,
                          VkImage image,
                          VkImageLayout oldLayout,
                          VkImageLayout newLayout,
                          VkPipelineStageFlags2 srcStage,
                          VkAccessFlags2 srcAccess,
                          VkPipelineStageFlags2 dstStage,
                          VkAccessFlags2 dstAccess,
                          VkImageSubresourceRange range)
    {
        ImageBarrierInfo barrier{};
        barrier.image = image;
        barrier.oldLayout = oldLayout;
        barrier.newLayout = newLayout;
        barrier.srcStage = srcStage;
        barrier.srcAccess = srcAccess;
        barrier.dstStage = dstStage;
        barrier.dstAccess = dstAccess;
        barrier.range = range;

        InsertBarrier(cmd, barrier);
    }

    void InsertBarrier(VkCommandBuffer cmd,
                       std::span<const MemoryBarrierInfo> memoryBarriers,
                       std::span<const BufferBarrierInfo> bufferBarriers,
                       std::span<const ImageBarrierInfo> imageBarriers)
    {
        if (memoryBarriers.empty() && bufferBarriers.empty() && imageBarriers.empty())
        {
            return;
        }

        std::vector<VkMemoryBarrier2> memBarriers;
        memBarriers.reserve(memoryBarriers.size());
        for (const auto& m : memoryBarriers)
        {
            VkMemoryBarrier2 barrier{};
            barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
            barrier.pNext = nullptr;
            barrier.srcStageMask = m.srcStage;
            barrier.srcAccessMask = m.srcAccess;
            barrier.dstStageMask = m.dstStage;
            barrier.dstAccessMask = m.dstAccess;

            memBarriers.push_back(barrier);
        }

        std::vector<VkBufferMemoryBarrier2> bufBarriers;
        bufBarriers.reserve(bufferBarriers.size());
        for (const auto& b : bufferBarriers)
        {
            VkBufferMemoryBarrier2 barrier{};
            barrier.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2;
            barrier.pNext = nullptr;
            barrier.srcStageMask = b.srcStage;
            barrier.srcAccessMask = b.srcAccess;
            barrier.dstStageMask = b.dstStage;
            barrier.dstAccessMask = b.dstAccess;
            barrier.srcQueueFamilyIndex = b.srcQueueFamilyIndex;
            barrier.dstQueueFamilyIndex = b.dstQueueFamilyIndex;
            barrier.buffer = b.buffer;
            barrier.offset = b.offset;
            barrier.size = b.size;

            bufBarriers.push_back(barrier);
        }

        std::vector<VkImageMemoryBarrier2> imgBarriers;
        imgBarriers.reserve(imageBarriers.size());
        for (const auto& img : imageBarriers)
        {
            VkImageMemoryBarrier2 barrier{};
            barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
            barrier.pNext = nullptr;
            barrier.srcStageMask = img.srcStage;
            barrier.srcAccessMask = img.srcAccess;
            barrier.dstStageMask = img.dstStage;
            barrier.dstAccessMask = img.dstAccess;
            barrier.oldLayout = img.oldLayout;
            barrier.newLayout = img.newLayout;
            barrier.srcQueueFamilyIndex = img.srcQueueFamilyIndex;
            barrier.dstQueueFamilyIndex = img.dstQueueFamilyIndex;
            barrier.image = img.image;
            barrier.subresourceRange = img.range;

            imgBarriers.push_back(barrier);
        }

        VkDependencyInfo depInfo{};
        depInfo.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
        depInfo.pNext = nullptr;
        depInfo.dependencyFlags = 0;
        depInfo.memoryBarrierCount = static_cast<uint32_t>(memBarriers.size());
        depInfo.pMemoryBarriers = memBarriers.empty() ? nullptr : memBarriers.data();
        depInfo.bufferMemoryBarrierCount = static_cast<uint32_t>(bufBarriers.size());
        depInfo.pBufferMemoryBarriers = bufBarriers.empty() ? nullptr : bufBarriers.data();
        depInfo.imageMemoryBarrierCount = static_cast<uint32_t>(imgBarriers.size());
        depInfo.pImageMemoryBarriers = imgBarriers.empty() ? nullptr : imgBarriers.data();

        vkCmdPipelineBarrier2(cmd, &depInfo);
    }

    void InsertBarrier(VkCommandBuffer cmd, const ImageBarrierInfo& barrier)
    {
        InsertBarrier(cmd, {}, {}, std::span<const ImageBarrierInfo>(&barrier, 1));
    }

    void InsertBarrier(VkCommandBuffer cmd, const BufferBarrierInfo& barrier)
    {
        InsertBarrier(cmd, {}, std::span<const BufferBarrierInfo>(&barrier, 1), {});
    }

    void InsertBarrier(VkCommandBuffer cmd, const MemoryBarrierInfo& barrier)
    {
        InsertBarrier(cmd, std::span<const MemoryBarrierInfo>(&barrier, 1), {}, {});
    }
} // namespace vkvw::Utils
