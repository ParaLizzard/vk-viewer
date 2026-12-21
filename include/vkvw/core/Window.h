// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// Window.h
// Abstracts GLFW windowing and creates KHR surface

#pragma once

#include <vector>
#include <vulkan/vulkan.h>
#include <GLFW/glfw3.h>

#include "CoreDefines.h"

namespace vkvw
{
    class EventDispatcher;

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

        void SetEventDispatcher(EventDispatcher* dispatcher) noexcept { eventDispatcher = dispatcher; }
        void SetCursorMode(bool locked);
        ENGINE_NODISCARD GLFWwindow* GetNativeHandle() const noexcept { return window; }

        void PollEvents() { glfwPollEvents(); }
        void WaitEvents() { glfwWaitEvents(); }
        ENGINE_NODISCARD bool ShouldClose() const { return glfwWindowShouldClose(window); }
        ENGINE_NODISCARD int GetWidth() const { return width; }
        ENGINE_NODISCARD int GetHeight() const { return height; }

    private:
        int width, height;
        bool framebufferResized = false;
        GLFWwindow* window;
        EventDispatcher* eventDispatcher = nullptr;

        double lastCursorX = 0.0;
        double lastCursorY = 0.0;
        bool firstCursor = true;
    };
}
