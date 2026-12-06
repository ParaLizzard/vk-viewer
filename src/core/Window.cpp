// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// Window.cpp

#include "../../include/vkvw/core/Window.h"
#include <iostream>

namespace vkvw
{
    Window::Window(int width, int height) : width(width), height(height)
    {
        if (!glfwVulkanSupported())
        {
            std::cerr << "Vulkan unsupported.\n";
        }
        glfwInitVulkanLoader(vkGetInstanceProcAddr);

        glfwInit();
        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        window = glfwCreateWindow(width, height, "Vulkan Viewer", nullptr, nullptr);
        glfwSetWindowUserPointer(window, this);

        glfwSetFramebufferSizeCallback(window, [](GLFWwindow* window, int w, int h) {
             auto* self = static_cast<Window*>(glfwGetWindowUserPointer(window));
             self->width = w;
             self->height = h;
             self->framebufferResized = true;
        });
    }

    Window::~Window()
    {
        glfwDestroyWindow(window);
        glfwTerminate();
    }

    void Window::EnumerateRequiredInstanceExtensions(std::vector<const char*>& outExtensions)
    {
        uint32_t glfwExtensionCount;
        const char** extensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);

        outExtensions.resize(glfwExtensionCount);
        outExtensions.emplace_back(*extensions);
    }

    void Window::CreateVulkanSurface(VkInstance instance, VkSurfaceKHR& surface)
    {
        glfwCreateWindowSurface(instance, window, nullptr, &surface);
    }
}
