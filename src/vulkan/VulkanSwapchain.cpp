// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// VulkanSwapchain.cpp

#include "../../include/vkvw/vulkan/VulkanSwapchain.h"
#include <algorithm>
#include <limits>
#include "vkvw/core/Assert.h"

namespace vkvw
{
    SwapChain::SwapChain(Context& context, Window& window)
        : context(context),
          window(window)
    {
        context.UpdateSurfaceCaps();
        activeFramesInFlight = ClampFramesInFlight(activeFramesInFlight);
        RecreateSyncFencesAndImageSemaphores();
        Recreate();
    }

    SwapChain::~SwapChain()
    {
        vkDeviceWaitIdle(context.Device());

        images.clear();

        if (swapchain != VK_NULL_HANDLE) {
            vkDestroySwapchainKHR(context.Device(), swapchain, nullptr);
        }

        for (auto sem : renderFinishedSemaphore) {
            if (sem != VK_NULL_HANDLE) {
                vkDestroySemaphore(context.Device(), sem, nullptr);
            }
        }

        for (auto sem : imageAvailableSemaphore) {
            if (sem != VK_NULL_HANDLE) {
                vkDestroySemaphore(context.Device(), sem, nullptr);
            }
        }

        for (auto fence : fences) {
            if (fence != VK_NULL_HANDLE) {
                vkDestroyFence(context.Device(), fence, nullptr);
            }
        }
    }

    std::optional<VkSurfaceFormatKHR> SwapChain::SelectSurfaceFormat() const
    {
        const auto& formats = context.GetCapabilities().surfaceFormats;
        for (const auto& fmt : formats) {
            if (fmt.format == activeFormat && fmt.colorSpace == activeColorSpace) {
                return fmt;
            }
        }

        return std::nullopt;
    }

    VkCompositeAlphaFlagBitsKHR SwapChain::SelectCompositeAlpha(VkCompositeAlphaFlagsKHR supported) const
    {
        constexpr VkCompositeAlphaFlagBitsKHR preferred[] = {
            VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
            VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
            VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
            VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR,
        };
        for (auto flag : preferred) {
            if (supported & flag) {
                return flag;
            }
        }
        return VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    }

    void SwapChain::RecreateRenderSemaphores()
    {
        for (auto sem : renderFinishedSemaphore) {
            if (sem != VK_NULL_HANDLE) {
                vkDestroySemaphore(context.Device(), sem, nullptr);
            }
        }

        renderFinishedSemaphore.assign(images.size(), VK_NULL_HANDLE);

        VkSemaphoreCreateInfo semInfo{};
        semInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        for (size_t i = 0; i < renderFinishedSemaphore.size(); ++i) {
            ENGINE_VERIFY(
                vkCreateSemaphore(context.Device(), &semInfo, nullptr, &renderFinishedSemaphore[i]) == VK_SUCCESS,
                "Failed to create render finished semaphore");
        }
    }
    uint32_t SwapChain::ClampFramesInFlight(uint32_t framesInFlight) const
    {
        const auto& caps = context.GetCapabilities().surface;
        uint32_t maxAllowed = MAX_FRAMES_IN_FLIGHT;
        if (caps.maxImageCount > 0) {
            maxAllowed = std::max(MIN_FRAMES_IN_FLIGHT, std::min(maxAllowed, caps.maxImageCount));
        }

        const uint32_t clamped = std::clamp(framesInFlight, MIN_FRAMES_IN_FLIGHT, maxAllowed);
        if (clamped != framesInFlight) {
            LOG_WARN("SwapChain", "Requested framesInFlight ({}) clamped to {} (allowed: {}..{})",
                     framesInFlight, clamped, MIN_FRAMES_IN_FLIGHT, maxAllowed);
        }
        return clamped;
    }

    void SwapChain::SetFramesInFlight(uint32_t framesInFlight)
    {
        context.UpdateSurfaceCaps();
        const uint32_t clamped = ClampFramesInFlight(framesInFlight);
        if (clamped == activeFramesInFlight) {
            return;
        }

        vkDeviceWaitIdle(context.Device());
        activeFramesInFlight = clamped;
        RecreateSyncFencesAndImageSemaphores();
        Recreate();
    }

    void SwapChain::RecreateSyncFencesAndImageSemaphores()
    {
        for (auto sem : imageAvailableSemaphore) {
            if (sem != VK_NULL_HANDLE) {
                vkDestroySemaphore(context.Device(), sem, nullptr);
            }
        }

        for (auto fence : fences) {
            if (fence != VK_NULL_HANDLE) {
                vkDestroyFence(context.Device(), fence, nullptr);
            }
        }

        imageAvailableSemaphore.assign(activeFramesInFlight, VK_NULL_HANDLE);
        fences.assign(activeFramesInFlight, VK_NULL_HANDLE);

        VkSemaphoreCreateInfo semInfo{};
        semInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

        VkFenceCreateInfo fenceInfo{};
        fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

        for (uint32_t i = 0; i < activeFramesInFlight; ++i) {
            ENGINE_VERIFY(
                vkCreateSemaphore(context.Device(), &semInfo, nullptr, &imageAvailableSemaphore[i]) == VK_SUCCESS,
                "Failed to create image available semaphore");
            ENGINE_VERIFY(vkCreateFence(context.Device(), &fenceInfo, nullptr, &fences[i]) == VK_SUCCESS,
                          "Failed to create frame fence");
        }

        frameIndex = 0;
    }

    bool SwapChain::Recreate()
    {
        context.UpdateSurfaceCaps();
        const auto& caps = context.GetCapabilities().surface;

        VkExtent2D actualExtent = caps.currentExtent;
        if (actualExtent.width == std::numeric_limits<uint32_t>::max()) {
            actualExtent = {
                static_cast<uint32_t>(window.GetWidth()),
                static_cast<uint32_t>(window.GetHeight())
            };
        }

        if (actualExtent.width == 0 || actualExtent.height == 0) {
            return false;
        }

        actualExtent.width = std::clamp(actualExtent.width, caps.minImageExtent.width, caps.maxImageExtent.width);
        actualExtent.height = std::clamp(actualExtent.height, caps.minImageExtent.height, caps.maxImageExtent.height);

        uint32_t minImageCount = std::max<uint32_t>(activeFramesInFlight, caps.minImageCount);
        if (caps.maxImageCount > 0) {
            minImageCount = std::min(minImageCount, caps.maxImageCount);
        }

        vkDeviceWaitIdle(context.Device());

        images.clear();


        extent = actualExtent;

        VkSwapchainKHR oldSwapchain = swapchain;
        VkSwapchainKHR newSwapchain = VK_NULL_HANDLE;

        VkSwapchainCreateInfoKHR info{};
        info.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
        info.surface = context.GetSurface();
        info.minImageCount = minImageCount;
        info.imageFormat = activeFormat;
        info.imageColorSpace = activeColorSpace;
        info.imageExtent = actualExtent;
        info.imageArrayLayers = 1;
        info.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        info.preTransform = caps.currentTransform;
        info.compositeAlpha = SelectCompositeAlpha(caps.supportedCompositeAlpha);
        info.presentMode = context.GetCapabilities().presentModes.contains(activePresentMode)
                               ? activePresentMode
                               : VK_PRESENT_MODE_FIFO_KHR;
        info.clipped = VK_TRUE;
        info.oldSwapchain = oldSwapchain;

        uint32_t graphicsFamily = context.GetIndices().graphicsFamily.value();
        uint32_t presentFamily = context.GetIndices().presentFamily.value();
        uint32_t queueFamilyIndices[] = { graphicsFamily, presentFamily };
        if (graphicsFamily == presentFamily) {
            info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        } else {
            info.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
            info.queueFamilyIndexCount = 2;
            info.pQueueFamilyIndices = queueFamilyIndices;
        }

        VkResult res = vkCreateSwapchainKHR(context.Device(), &info, nullptr, &newSwapchain);
        if (oldSwapchain != VK_NULL_HANDLE) {
            vkDestroySwapchainKHR(context.Device(), oldSwapchain, nullptr);
            swapchain = VK_NULL_HANDLE;
        }
        ENGINE_VERIFY(res == VK_SUCCESS, "Swapchain creation has failed");
        swapchain = newSwapchain;

        uint32_t imageCount = 0;
        ENGINE_VERIFY(vkGetSwapchainImagesKHR(context.Device(), swapchain, &imageCount, nullptr) == VK_SUCCESS,
                      "Failed to query swapchain image count");
        std::vector<VkImage> rawImages(imageCount);
        ENGINE_VERIFY(vkGetSwapchainImagesKHR(context.Device(), swapchain, &imageCount, rawImages.data()) == VK_SUCCESS,
                      "Failed to retrieve swapchain images");

        images.reserve(rawImages.size());
        for (VkImage rawImg : rawImages) {
            images.emplace_back(context, rawImg, surfaceFormat.format, extent);
        }

        RecreateRenderSemaphores();

        return true;
    }

    bool SwapChain::PresentFrame()
    {
        VkPresentInfoKHR presentInfo{};
        presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
        presentInfo.waitSemaphoreCount = 1;
        presentInfo.pWaitSemaphores = &renderFinishedSemaphore[imageIndex];
        presentInfo.swapchainCount = 1;
        presentInfo.pSwapchains = &swapchain;
        presentInfo.pImageIndices = &imageIndex;

        VkResult res = vkQueuePresentKHR(context.GetPresentQueue(), &presentInfo);
        bool resized = window.GetFrameBufferResized();
        if (res == VK_ERROR_OUT_OF_DATE_KHR || res == VK_SUBOPTIMAL_KHR || resized) {
            Recreate();
            if (res != VK_ERROR_OUT_OF_DATE_KHR) {
                frameIndex = (frameIndex + 1) % activeFramesInFlight;
            }
            return res == VK_SUCCESS || res == VK_SUBOPTIMAL_KHR;
        }

        ENGINE_VERIFY(res == VK_SUCCESS, "Failed to present swapchain");
        frameIndex = (frameIndex + 1) % activeFramesInFlight;
        return true;
    }

    bool SwapChain::AcquireNextImage()
    {
        if (swapchain == VK_NULL_HANDLE || extent.width == 0 || extent.height == 0) {
            if (!Recreate()) {
                return false;
            }
        }

        vkWaitForFences(context.Device(), 1, &fences[frameIndex], VK_TRUE, UINT64_MAX);

        VkResult res = vkAcquireNextImageKHR(
            context.Device(),
            swapchain,
            UINT64_MAX,
            imageAvailableSemaphore[frameIndex],
            VK_NULL_HANDLE,
            &imageIndex);

        if (res == VK_ERROR_OUT_OF_DATE_KHR) {
            Recreate();
            return false;
        }

        ENGINE_VERIFY(res == VK_SUCCESS || res == VK_SUBOPTIMAL_KHR, "Acquiring image has failed");
        vkResetFences(context.Device(), 1, &fences[frameIndex]);
        return true;
    }
}
