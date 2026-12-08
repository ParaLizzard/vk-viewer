#pragma once

#include "Context.h"

namespace vkvw
{


    class SwapChain
    {
    public:
        SwapChain(Context& context, Window& window);
        ~SwapChain();

        bool Recreate();
        bool PresentFrame();

    private:
        static const int FRAMES_IN_FLIGHT = 2;
        static const VkFormat CURRENT_FORMAT = VK_FORMAT_B8G8R8A8_SRGB;
        static const VkColorSpaceKHR CURRENT_COLOR_SPACE = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
        static const VkPresentModeKHR CURRENT_PRESENT_MODE = VK_PRESENT_MODE_MAILBOX_KHR;

        Context& context;
        Window& window;

        VkSwapchainKHR swapChain = VK_NULL_HANDLE;
    };
}