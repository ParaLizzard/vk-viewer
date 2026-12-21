// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// Window.cpp

#include "vkvw/core/Window.h"
#include "vkvw/core/Assert.h"
#include <iostream>
#include "vkvw/event/EventDispatcher.h"
#include "vkvw/event/WindowEvents.h"
#include "vkvw/event/KeyEvents.h"
#include "vkvw/event/MouseEvents.h"
#include "vkvw/input/InputCodes.h"
#include <string_view>
#include <vector>

namespace vkvw
{
    Window::Window(int width, int height) : width(width), height(height)
    {
        glfwInitVulkanLoader(vkGetInstanceProcAddr);

        ENGINE_VERIFY(glfwInit(), "Failed to initialize window");
        ENGINE_VERIFY(glfwVulkanSupported(), "Vulkan is not supported on your device!");

        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        window = glfwCreateWindow(width, height, "Vulkan Viewer", nullptr, nullptr);
        glfwSetWindowUserPointer(window, this);

        glfwSetFramebufferSizeCallback(window, [](GLFWwindow* wnd, int w, int h) {
            auto* self = static_cast<Window*>(glfwGetWindowUserPointer(wnd));
            self->width = w;
            self->height = h;
            self->framebufferResized = true;
            if (self->eventDispatcher)
            {
                self->eventDispatcher->Emit<WindowResizeEvent>(
                    static_cast<uint32_t>(w), static_cast<uint32_t>(h));
            }
        });

        glfwSetWindowFocusCallback(window, [](GLFWwindow* wnd, int focused) {
            auto* self = static_cast<Window*>(glfwGetWindowUserPointer(wnd));
            if (focused == GLFW_TRUE) self->firstCursor = true;
            if (self->eventDispatcher)
            {
                self->eventDispatcher->Emit<WindowFocusEvent>(focused == GLFW_TRUE);
            }
        });

        glfwSetWindowIconifyCallback(window, [](GLFWwindow* wnd, int iconified) {
            auto* self = static_cast<Window*>(glfwGetWindowUserPointer(wnd));
            if (self->eventDispatcher)
            {
                self->eventDispatcher->Emit<WindowIconifyEvent>(iconified == GLFW_TRUE);
            }
        });

        glfwSetWindowContentScaleCallback(window, [](GLFWwindow* wnd, float xscale, float yscale) {
            auto* self = static_cast<Window*>(glfwGetWindowUserPointer(wnd));
            if (self->eventDispatcher)
            {
                self->eventDispatcher->Emit<WindowContentScaleEvent>(xscale, yscale);
            }
        });

        glfwSetWindowCloseCallback(window, [](GLFWwindow* wnd) {
            auto* self = static_cast<Window*>(glfwGetWindowUserPointer(wnd));
            if (self->eventDispatcher)
            {
                self->eventDispatcher->Emit<WindowCloseEvent>();
            }
        });

        glfwSetDropCallback(window, [](GLFWwindow* wnd, int pathCount, const char* paths[]) {
            auto* self = static_cast<Window*>(glfwGetWindowUserPointer(wnd));
            if (!self->eventDispatcher || pathCount <= 0) return;

            std::vector<std::string_view> views;
            views.reserve(static_cast<size_t>(pathCount));
            for (int i = 0; i < pathCount; ++i)
            {
                views.emplace_back(paths[i]);
            }
            self->eventDispatcher->Emit<WindowDropFilesEvent>(views);
        });

        glfwSetKeyCallback(window, [](GLFWwindow* wnd, int key, int /*scancode*/, int action, int /*mods*/) {
            auto* self = static_cast<Window*>(glfwGetWindowUserPointer(wnd));
            if (!self->eventDispatcher || key < 0) return;

            const auto keyCode = static_cast<KeyCode>(key);
            if (action == GLFW_PRESS)
            {
                self->eventDispatcher->Emit<KeyPressedEvent>(keyCode, false);
            }
            else if (action == GLFW_REPEAT)
            {
                self->eventDispatcher->Emit<KeyPressedEvent>(keyCode, true);
            }
            else if (action == GLFW_RELEASE)
            {
                self->eventDispatcher->Emit<KeyReleasedEvent>(keyCode);
            }
        });

        glfwSetCharCallback(window, [](GLFWwindow* wnd, unsigned int codepoint) {
            auto* self = static_cast<Window*>(glfwGetWindowUserPointer(wnd));
            if (self->eventDispatcher)
            {
                self->eventDispatcher->Emit<KeyTypedEvent>(static_cast<uint32_t>(codepoint));
            }
        });

        glfwSetMouseButtonCallback(window, [](GLFWwindow* wnd, int button, int action, int /*mods*/) {
            auto* self = static_cast<Window*>(glfwGetWindowUserPointer(wnd));
            if (!self->eventDispatcher || button < 0 || button >= static_cast<int>(MouseButton::Count)) return;

            const auto btn = static_cast<MouseButton>(button);
            if (action == GLFW_PRESS)
            {
                self->eventDispatcher->Emit<MouseButtonPressedEvent>(btn);
            }
            else if (action == GLFW_RELEASE)
            {
                self->eventDispatcher->Emit<MouseButtonReleasedEvent>(btn);
            }
        });

        glfwSetCursorPosCallback(window, [](GLFWwindow* wnd, double xpos, double ypos) {
            auto* self = static_cast<Window*>(glfwGetWindowUserPointer(wnd));
            if (self->firstCursor)
            {
                self->lastCursorX = xpos;
                self->lastCursorY = ypos;
                self->firstCursor = false;
            }

            const float dx = static_cast<float>(xpos - self->lastCursorX);
            const float dy = static_cast<float>(ypos - self->lastCursorY);
            self->lastCursorX = xpos;
            self->lastCursorY = ypos;

            if (self->eventDispatcher)
            {
                self->eventDispatcher->Emit<MouseMovedEvent>(
                    static_cast<float>(xpos), static_cast<float>(ypos));
                if (dx != 0.0f || dy != 0.0f)
                {
                    self->eventDispatcher->Emit<MouseRawDeltaEvent>(dx, dy);
                }
            }
        });

        glfwSetScrollCallback(window, [](GLFWwindow* wnd, double xoffset, double yoffset) {
            auto* self = static_cast<Window*>(glfwGetWindowUserPointer(wnd));
            if (self->eventDispatcher)
            {
                self->eventDispatcher->Emit<MouseScrolledEvent>(
                    static_cast<float>(xoffset), static_cast<float>(yoffset));
            }
        });

        glfwSetCursorEnterCallback(window, [](GLFWwindow* wnd, int entered) {
            auto* self = static_cast<Window*>(glfwGetWindowUserPointer(wnd));
            if (self->eventDispatcher)
            {
                self->eventDispatcher->Emit<MouseEnterEvent>(entered == GLFW_TRUE);
            }
        });
    }

    Window::~Window()
    {
        if (window != nullptr)
        {
            glfwDestroyWindow(window);
        }
        glfwTerminate();
    }

    void Window::EnumerateRequiredInstanceExtensions(std::vector<const char*>& outExtensions)
    {
        uint32_t glfwExtensionCount = 0;
        const char** extensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);
        ENGINE_ASSERT(extensions != nullptr, "Failed to get required GLFW Vulkan instance extensions");

        outExtensions.insert(outExtensions.end(), extensions, extensions + glfwExtensionCount);
    }

    void Window::CreateVulkanSurface(VkInstance instance, VkSurfaceKHR& surface)
    {
        VkResult res = glfwCreateWindowSurface(instance, window, nullptr, &surface);
        ENGINE_ASSERT(res == VK_SUCCESS, "Failed to create Vulkan window surface");
    }

    void Window::SetCursorMode(bool locked)
    {
        glfwSetInputMode(window, GLFW_CURSOR, locked ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
        if (locked && glfwRawMouseMotionSupported())
        {
            glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
        }
        else
        {
            glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_FALSE);
        }
        firstCursor = true;
    }
}