// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// FrameRing.cpp

#include "vkvw/vulkan/FrameRing.h"
#include <algorithm>
#include "vkvw/vulkan/VulkanBindlessManager.h"
#include "vkvw/vulkan/VulkanCommandEncoder.h"

namespace vkvw
{
    FrameRing::FrameRing(Context& context, BindlessManager& bindless, uint32_t framesInFlight,
                         VkDeviceSize perFrameUploadBytes)
        : context(context),
          bindless(bindless),
          framesInFlight(std::clamp(framesInFlight, SwapChain::MIN_FRAMES_IN_FLIGHT, SwapChain::MAX_FRAMES_IN_FLIGHT)),
          perFrameUploadBytes(perFrameUploadBytes)
    {
        InitSlots();
        encoder = std::make_unique<VulkanCommandEncoder>(context, bindless);
    }

    FrameRing::~FrameRing()
    {
        vkDeviceWaitIdle(context.Device());
        DestroySlots();
    }

    void FrameRing::InitSlots()
    {
        BufferDesc desc{};
        desc.debugName = "FrameRingUploadBuffer";
        desc.memoryUsage = MemoryUsage::CPU_TO_GPU;
        desc.size = perFrameUploadBytes * framesInFlight;
        desc.usage = BufferUsage::STORAGE | BufferUsage::UNIFORM | BufferUsage::VERTEX | BufferUsage::INDEX |
                     BufferUsage::STAGING;

        ringUploadBuffer = std::make_unique<Buffer>(context, desc);

        slots.resize(framesInFlight);
        for (uint32_t i = 0; i < framesInFlight; ++i) {
            auto& slot = slots[i];
            slot.frameIndex = i;

            VkCommandPoolCreateInfo poolInfo{};
            poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
            poolInfo.queueFamilyIndex = context.GetIndices().graphicsFamily.value();
            poolInfo.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;

            ENGINE_VERIFY(vkCreateCommandPool(context.Device(), &poolInfo, nullptr, &slot.commandPool) == VK_SUCCESS,
                          "Failed to create frame command pool");

            VkCommandBufferAllocateInfo allocInfo{};
            allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
            allocInfo.commandPool = slot.commandPool;
            allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
            allocInfo.commandBufferCount = 1;

            ENGINE_VERIFY(vkAllocateCommandBuffers(context.Device(), &allocInfo, &slot.commandBuffer) == VK_SUCCESS,
                          "Failed to allocate frame command buffer");

            slot.uploadArena = std::make_unique<LinearBufferArena>(
                *ringUploadBuffer,
                i * perFrameUploadBytes,
                perFrameUploadBytes
                );
        }
    }

    void FrameRing::DestroySlots()
    {
        FlushAllDeletions();

        for (auto& slot : slots) {
            if (slot.commandPool != VK_NULL_HANDLE) {
                vkDestroyCommandPool(context.Device(), slot.commandPool, nullptr);
                slot.commandPool = VK_NULL_HANDLE;
                slot.commandBuffer = VK_NULL_HANDLE;
            }
        }
        slots.clear();
        ringUploadBuffer.reset();
    }

    void FrameRing::Resize(uint32_t newFramesInFlight)
    {
        const uint32_t clamped = std::clamp(
            newFramesInFlight, SwapChain::MIN_FRAMES_IN_FLIGHT, SwapChain::MAX_FRAMES_IN_FLIGHT);
        if (clamped == framesInFlight) {
            return;
        }

        vkDeviceWaitIdle(context.Device());
        DestroySlots();
        framesInFlight = clamped;
        currentFrame = 0;
        InitSlots();
    }

    ICommandEncoder* FrameRing::BeginFrame(SwapChain& swapchain)
    {
        const uint32_t swapchainFrames = swapchain.GetFramesInFlight();
        if (swapchainFrames != framesInFlight) {
            Resize(swapchainFrames);
            bindless.SetFramesInFlight(framesInFlight);
        }

        currentFrame = swapchain.GetFrameIndex();

        if (!swapchain.AcquireNextImage()) return nullptr;

        bindless.BeginFrame(currentFrame);

        auto& slot = slots[currentFrame];
        slot.FlushDeletions();
        slot.uploadArena->Reset();
        vkResetCommandPool(context.Device(), slot.commandPool, 0);

        VkCommandBufferBeginInfo beginInfo{};
        beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

        vkBeginCommandBuffer(slot.commandBuffer, &beginInfo);

        encoder->SetCommandBuffer(slot.commandBuffer);

        encoder->ImageBarrier(
            swapchain.GetCurrentImage().GetHandle(),
            VK_IMAGE_LAYOUT_UNDEFINED,
            VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
            VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, 0,
            VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
            VK_IMAGE_ASPECT_COLOR_BIT);

        return encoder.get();
    }

    bool FrameRing::EndFrame(SwapChain& swapchain)
    {
        encoder->ImageBarrier(
            swapchain.GetCurrentImage().GetHandle(),
            VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
            VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
            VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
            VK_PIPELINE_STAGE_2_NONE, 0,
            VK_IMAGE_ASPECT_COLOR_BIT);

        auto& slot = slots[currentFrame];
        ENGINE_VERIFY(vkEndCommandBuffer(slot.commandBuffer) == VK_SUCCESS,
                      "Failed to end frame command buffer");

        VkSemaphoreSubmitInfo waitSemaphoreInfo{};
        waitSemaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
        waitSemaphoreInfo.semaphore = swapchain.GetImageAvailableSemaphore();
        waitSemaphoreInfo.stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;

        VkCommandBufferSubmitInfo cmdBufferInfo{};
        cmdBufferInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
        cmdBufferInfo.commandBuffer = slot.commandBuffer;

        VkSemaphoreSubmitInfo signalSemaphoreInfo{};
        signalSemaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
        signalSemaphoreInfo.semaphore = swapchain.GetRenderFinishedSemaphore();
        signalSemaphoreInfo.stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;

        VkSubmitInfo2 submitInfo{};
        submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
        submitInfo.waitSemaphoreInfoCount = 1;
        submitInfo.pWaitSemaphoreInfos = &waitSemaphoreInfo;
        submitInfo.commandBufferInfoCount = 1;
        submitInfo.pCommandBufferInfos = &cmdBufferInfo;
        submitInfo.signalSemaphoreInfoCount = 1;
        submitInfo.pSignalSemaphoreInfos = &signalSemaphoreInfo;

        ENGINE_VERIFY(
            vkQueueSubmit2(context.GetGraphicsQueue(), 1, &submitInfo, swapchain.GetInFlightFence()) == VK_SUCCESS,
            "Failed to submit frame command buffer");

        return swapchain.PresentFrame();
    }

    void FrameRing::DeferDelete(std::function<void()> fn)
    {
        auto& slot = slots[currentFrame];
        slot.DeferDelete(std::move(fn));
    }

    void FrameRing::FlushAllDeletions()
    {
        for (auto& slot : slots) {
            slot.FlushDeletions();
        }
    }
}
