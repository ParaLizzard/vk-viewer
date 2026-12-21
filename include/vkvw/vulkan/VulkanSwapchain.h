// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// VulkanSwapchain.h
// Vulkan swapchain abstraction

#pragma once

#include "Context.h"
#include "VulkanImage.h"
#include "vkvw/core/CoreDefines.h"

namespace vkvw
{

    class SwapChain
    {
    public:
        SwapChain(Context& context, Window& window);
        ~SwapChain();

        ENGINE_NON_COPYABLE(SwapChain);
        ENGINE_NON_MOVABLE(SwapChain);

        bool Recreate();
        bool PresentFrame();
        bool AcquireNextImage();

        static constexpr int FRAMES_IN_FLIGHT = 2;
        static constexpr VkFormat CURRENT_FORMAT = VK_FORMAT_B8G8R8A8_UNORM;
        static constexpr VkColorSpaceKHR CURRENT_COLOR_SPACE = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
        static constexpr VkPresentModeKHR CURRENT_PRESENT_MODE = VK_PRESENT_MODE_MAILBOX_KHR;

        // Getters
        Image& GetCurrentImage() { return images[imageIndex]; }
        ENGINE_NODISCARD uint32_t GetFrameIndex() const { return frameIndex; }
        ENGINE_NODISCARD uint32_t GetImageIndex() const { return imageIndex; }
        ENGINE_NODISCARD VkSemaphore GetImageAvailableSemaphore() const { return imageAvailableSemaphore[frameIndex]; }
        ENGINE_NODISCARD VkSemaphore GetRenderFinishedSemaphore() const { return renderFinishedSemaphore[imageIndex]; }
        ENGINE_NODISCARD VkFence GetInFlightFence() const { return fences[frameIndex]; }
        ENGINE_NODISCARD VkFormat GetFormat() const { return surfaceFormat.format; }
        ENGINE_NODISCARD VkExtent2D GetExtent() const { return extent; }

    private:
        ENGINE_NODISCARD VkSurfaceFormatKHR SelectSurfaceFormat() const;
        ENGINE_NODISCARD VkCompositeAlphaFlagBitsKHR SelectCompositeAlpha(VkCompositeAlphaFlagsKHR supported) const;
        void RecreateRenderSemaphores();

        uint32_t imageIndex = 0;
        uint32_t frameIndex = 0;

        Context& context;
        Window& window;

        VkSwapchainKHR swapchain = VK_NULL_HANDLE;
        VkSurfaceFormatKHR surfaceFormat{ CURRENT_FORMAT, CURRENT_COLOR_SPACE };
        VkExtent2D extent{};
        std::vector<VkSemaphore> renderFinishedSemaphore;
        std::vector<VkSemaphore> imageAvailableSemaphore;
        std::vector<VkFence> fences;
        std::vector<Image> images;
    };
}
