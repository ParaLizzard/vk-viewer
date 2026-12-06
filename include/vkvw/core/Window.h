// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// Window.h
// Abstracts GLFW windowing and creates KHR surface

#pragma once

#include <vector>
#include <vulkan/vulkan.h>
#include <GLFW/glfw3.h>

namespace vkvw
{
    class Window
    {
    public:
        Window(int width, int height);
        ~Window();

        // Non-copyable, non-movable
        Window(const Window&) = delete;
        Window& operator=(const Window&) = delete;
        Window(Window&&) noexcept = delete;
        Window& operator=(Window&&) noexcept = delete;

        /**
        * @brief Enumerates required GLFW vulkan instance extensions
        *
        * @param outExtensions   Outs required extensions
        */
        void EnumerateRequiredInstanceExtensions(std::vector<const char*>& outExtensions);

        /**
        * @brief Creates surface vulkan interface
        *
        * @param instance   Vulkan instance object required for surface creation
        * @param surface   Outs Vulkan surface interface
        */
        void CreateVulkanSurface(VkInstance instance, VkSurfaceKHR& surface);

        /**
        * @brief Whether the framebuffer was resized
        */
        bool GetFrameBufferResized()
        {
            bool bResized = framebufferResized;
            framebufferResized = false;
            return bResized;
        }

        void PollEvents() { glfwPollEvents(); }
        bool ShouldClose() const {return glfwWindowShouldClose(window);}
        int GetWidth() const { return width; }
        int GetHeight() const { return height; }

    private:
        int width,height;
        bool framebufferResized = false;
        GLFWwindow* window;
    };
}
