// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// WindowEvents.h
// Defines all Window events

#pragma once
#include <span>

#include "Event.h"
#include <vector>
#include <string>

namespace vkvw
{
    /**
     *  @brief Window has been resized
     */
    class WindowResizeEvent : public Event
    {
    public:
        WindowResizeEvent(uint32_t width, uint32_t height)
            : width(width),
              height(height)
        {
        }

        ENGINE_NODISCARD uint32_t GetWidth() const noexcept { return width; }
        ENGINE_NODISCARD uint32_t GetHeight() const noexcept { return height; }

        EVENT_CLASS_TYPE(WindowResize)

    private:
        uint32_t width, height;
    };

    /**
     *  @brief Window scale has been changed
     */
    class WindowContentScaleEvent : public Event
    {
    public:
        WindowContentScaleEvent(float scaleX, float scaleY)
            : scaleX(scaleX),
              scaleY(scaleY)
        {
        }

        ENGINE_NODISCARD float GetScaleX() const noexcept { return scaleX; }
        ENGINE_NODISCARD float GetScaleY() const noexcept { return scaleY; }

        EVENT_CLASS_TYPE(WindowContentScale)

    private:
        float scaleX, scaleY;
    };

    /**
     *  @brief Window focus status has been changed
     */
    class WindowFocusEvent : public Event
    {
    public:
        explicit WindowFocusEvent(bool isFocused)
            : isFocused(isFocused)
        {
        }

        ENGINE_NODISCARD bool IsFocused() const noexcept { return isFocused; }

        EVENT_CLASS_TYPE(WindowFocused)

    private:
        bool isFocused;
    };

    /**
     *  @brief Window has been minimized
     */
    class WindowIconifyEvent : public Event
    {
    public:
        explicit WindowIconifyEvent(bool isIconified)
            : isIconified(isIconified)
        {
        }

        ENGINE_NODISCARD bool IsIconified() const noexcept { return isIconified; }

        EVENT_CLASS_TYPE(WindowIconify)

    private:
        bool isIconified;
    };

    /**
     *  @brief Window has been closed
     */
    class WindowCloseEvent : public Event
    {
    public:
        WindowCloseEvent() = default;

        EVENT_CLASS_TYPE(WindowClose)
    };

    /**
     *  @brief Files have been dropped over window area
     */
    class WindowDropFilesEvent : public Event
    {
    public:
        explicit WindowDropFilesEvent(std::span<const std::string_view> paths)
            : filePaths(paths)
        {
        }

        ENGINE_NODISCARD std::span<const std::string_view> GetFiles() const noexcept { return filePaths; }

        EVENT_CLASS_TYPE(WindowDropFiles)

    private:
        std::span<const std::string_view> filePaths;
    };

}
