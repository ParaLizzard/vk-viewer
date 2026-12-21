// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// FrameRing.h
// Handles frame loop

#pragma once

#include <array>
#include <functional>
#include <memory>
#include <ranges>
#include <vector>
#include <vulkan/vulkan.h>

#include "vkvw/core/CoreDefines.h"
#include "vkvw/vulkan/CommandEncoder.h"
#include "vkvw/vulkan/LinearBufferArena.h"
#include "vkvw/vulkan/VulkanBuffer.h"
#include "vkvw/vulkan/VulkanSwapchain.h"


namespace vkvw
{

    class Context;
    class BindlessManager;
    class VulkanCommandEncoder;

    /**
     *  @brief Defines render context for a single frame
     */
    struct FrameSlot
    {
        uint32_t frameIndex = 0;
        VkCommandPool commandPool = VK_NULL_HANDLE;
        VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
        std::unique_ptr<LinearBufferArena> uploadArena;
        std::vector<std::function<void()>> deletionQueue;

        void DeferDelete(std::function<void()> fn)
        {
            deletionQueue.push_back(std::move(fn));
        }

        void FlushDeletions()
        {
            for (auto& it : std::ranges::reverse_view(deletionQueue)) {
                it();
            }
            deletionQueue.clear();
        }
    };

    class FrameRing
    {
    public:
        static constexpr uint32_t FRAMES_IN_FLIGHT = SwapChain::FRAMES_IN_FLIGHT;

        FrameRing(Context& context, BindlessManager& bindless, VkDeviceSize perFrameUploadBytes = 8 * 1024 * 1024);
        ~FrameRing();

        ENGINE_NON_COPYABLE(FrameRing)
        ENGINE_NON_MOVABLE(FrameRing)

        /**
         *  @brief Begins rendering and resources
         *
         *  @param swapchain Swapchain to use
         *  @return Returns command encoder if success otherwise nullptr when swapchain needs recreation
         */
        ICommandEncoder* BeginFrame(SwapChain& swapchain);

        /**
         *  @brief Finalizes rendered frame
         *
         *  @param swapchain Swapchain to use
         *  @return Returns true if success
         */
        bool EndFrame(SwapChain& swapchain);

        /**
         *  @brief Enqueues resource destruction safely after current frame finishes on GPU
         *
         * @param fn Callback to call
         */
        void DeferDelete(std::function<void()> fn);
        void FlushAllDeletions();

        ENGINE_NODISCARD FrameSlot& GetCurrentSlot() noexcept { return slots[currentFrame]; }
        ENGINE_NODISCARD LinearBufferArena& GetUploadArena() noexcept { return *slots[currentFrame].uploadArena; }
        ENGINE_NODISCARD uint32_t GetCurrentFrameIndex() const noexcept { return currentFrame; }

    private:
        Context& context;
        BindlessManager& bindless;
        uint32_t currentFrame = 0;

        std::unique_ptr<Buffer> ringUploadBuffer;
        std::array<FrameSlot, FRAMES_IN_FLIGHT> slots{};
        std::unique_ptr<VulkanCommandEncoder> encoder;
    };
}
