// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// VulkanSwapchain.h
// Vulkan swapchain abstraction

#pragma once

#include "Context.h"
#include "VulkanImage.h"
#include "vkvw/core/CoreDefines.h"
#include "vkvw/core/Log.h"

namespace vkvw
{

    class SwapChain
    {
    public:
        static constexpr uint32_t MIN_FRAMES_IN_FLIGHT = 1;
        static constexpr uint32_t MAX_FRAMES_IN_FLIGHT = 3;
        static constexpr uint32_t DEFAULT_FRAMES_IN_FLIGHT = 2;

        SwapChain(Context& context, Window& window);
        ~SwapChain();

        ENGINE_NON_COPYABLE(SwapChain);
        ENGINE_NON_MOVABLE(SwapChain);

        bool Recreate();
        bool PresentFrame();
        bool AcquireNextImage();

        // Getters and setters
        Image& GetCurrentImage() { return images[imageIndex]; }
        ENGINE_NODISCARD uint32_t GetFrameIndex() const { return frameIndex; }
        ENGINE_NODISCARD uint32_t GetImageIndex() const { return imageIndex; }
        ENGINE_NODISCARD VkSemaphore GetImageAvailableSemaphore() const { return imageAvailableSemaphore[frameIndex]; }
        ENGINE_NODISCARD VkSemaphore GetRenderFinishedSemaphore() const { return renderFinishedSemaphore[imageIndex]; }
        ENGINE_NODISCARD VkFence GetInFlightFence() const { return fences[frameIndex]; }
        ENGINE_NODISCARD VkFormat GetFormat() const { return surfaceFormat.format; }
        ENGINE_NODISCARD VkExtent2D GetExtent() const { return extent; }
        ENGINE_NODISCARD VkSwapchainKHR GetSwapchain() const { return swapchain; }
        ENGINE_NODISCARD uint32_t GetFramesInFlight() const { return activeFramesInFlight; }

        void SetFramesInFlight(uint32_t framesInFlight);
        void SetColorSpace(VkColorSpaceKHR colorSpace)
        {
            VkColorSpaceKHR oldColorSpace = activeColorSpace;
            activeColorSpace = colorSpace;
            std::optional<VkSurfaceFormatKHR> selectedFormat = SelectSurfaceFormat();
            if (selectedFormat != std::nullopt) {
                surfaceFormat = selectedFormat.value();
            } else {
                activeColorSpace = oldColorSpace;
                LOG_WARN("Swapcahin", "Color space is not supported, previous surface format is used");
                return;
            }

            Recreate();
        }
        void SetFormat(VkFormat format)
        {
            VkFormat oldFormat = activeFormat;
            activeFormat = format;
            std::optional<VkSurfaceFormatKHR> selectedFormat = SelectSurfaceFormat();
            if (selectedFormat != std::nullopt) {
                surfaceFormat = selectedFormat.value();
            } else {
                activeFormat = oldFormat;
                LOG_WARN("Swapcahin", "Format is not supported, previous surface format is used");
                return;
            }

            Recreate();
        }
        void SetPresentMode(VkPresentModeKHR presentMode)
        {
            if (!context.GetCapabilities().presentModes.contains(presentMode)) {
                LOG_WARN("Swapcahin", "Present mode is not supported, previous present mode is used");
            } else {
                activePresentMode = presentMode;
            }

            Recreate();
        }

    private:
        ENGINE_NODISCARD std::optional<VkSurfaceFormatKHR> SelectSurfaceFormat() const;
        ENGINE_NODISCARD VkCompositeAlphaFlagBitsKHR SelectCompositeAlpha(VkCompositeAlphaFlagsKHR supported) const;
        void RecreateRenderSemaphores();
        void RecreateSyncFencesAndImageSemaphores();
        ENGINE_NODISCARD uint32_t ClampFramesInFlight(uint32_t framesInFlight) const;

        uint32_t activeFramesInFlight = DEFAULT_FRAMES_IN_FLIGHT;
        VkFormat activeFormat = VK_FORMAT_B8G8R8A8_UNORM;
        VkColorSpaceKHR activeColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
        VkPresentModeKHR activePresentMode = VK_PRESENT_MODE_MAILBOX_KHR;

        uint32_t imageIndex = 0;
        uint32_t frameIndex = 0;

        Context& context;
        Window& window;

        VkSwapchainKHR swapchain = VK_NULL_HANDLE;
        VkSurfaceFormatKHR surfaceFormat{ activeFormat, activeColorSpace };
        VkExtent2D extent{};
        std::vector<VkSemaphore> renderFinishedSemaphore;
        std::vector<VkSemaphore> imageAvailableSemaphore;
        std::vector<VkFence> fences;
        std::vector<Image> images;
    };
}
