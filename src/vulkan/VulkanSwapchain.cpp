#include "../../include/vkvw/vulkan/VulkanSwapchain.h"

#include <limits>

namespace vkvw
{
    SwapChain::SwapChain(Context& context, Window& window):context(context),window(window)
    {
        Recreate();
    }

    SwapChain::~SwapChain()
    {
        vkDestroySwapchainKHR(context.Device(), swapChain, nullptr);
    }

    bool SwapChain::Recreate()
    {
        VkExtent2D actualExtent{};

        // Wayland sometimes returns UINT32MAX
        if (context.GetCapabilities().surface.currentExtent.width != std::numeric_limits<uint32_t>::max()) {
            actualExtent = context.GetCapabilities().surface.currentExtent;
        } else
        {
            actualExtent = {
                static_cast<uint32_t>(window.GetWidth()),
                static_cast<uint32_t>(window.GetHeight())
            };
        }

        actualExtent.width = std::clamp(actualExtent.width,
                                        context.GetCapabilities().surface.minImageExtent.width,
                                        context.GetCapabilities().surface.maxImageExtent.width);
        actualExtent.height = std::clamp(actualExtent.height,
                                         context.GetCapabilities().surface.minImageExtent.height,
                                         context.GetCapabilities().surface.maxImageExtent.height);

        VkSwapchainCreateInfoKHR info{};
        info.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
        info.surface = context.GetSurface();
        info.minImageCount = SwapChain::FRAMES_IN_FLIGHT;
        info.imageFormat = SwapChain::CURRENT_FORMAT;
        info.imageColorSpace = SwapChain::CURRENT_COLOR_SPACE;
        info.imageExtent = actualExtent;
        info.imageArrayLayers = 1;
        info.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        info.preTransform = context.GetCapabilities().surface.currentTransform;
        info.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        info.presentMode = context.GetCapabilities().presentModes.contains(CURRENT_PRESENT_MODE) ?
                            CURRENT_PRESENT_MODE : VK_PRESENT_MODE_FIFO_KHR;
        info.clipped = true;
        info.oldSwapchain = swapChain;
        info.flags = 0;

        uint32_t graphicsFamily = context.GetIndices().graphicsFamily.value();
        uint32_t presentFamily = context.GetIndices().presentFamily.value();
        if ( graphicsFamily == presentFamily) {
            info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
            info.queueFamilyIndexCount = 0;
            info.pQueueFamilyIndices = nullptr;
        } else {
            uint32_t queueFamilyIndices[] = {graphicsFamily, presentFamily};
            info.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
            info.queueFamilyIndexCount = 2;
            info.pQueueFamilyIndices = queueFamilyIndices;
        }

        info.pNext = nullptr;
        vkCreateSwapchainKHR(context.Device(), &info, nullptr, &swapChain);
    }

    bool SwapChain::PresentFrame()
    {
        vkQueuePresentKHR()
    }
}
