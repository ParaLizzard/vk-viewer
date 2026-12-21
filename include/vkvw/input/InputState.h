// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// InputMapping.h
// Defines input states

#pragma once
#include <array>
#include <cstddef>
#include "InputCodes.h"

namespace vkvw
{
    struct InputState
    {
        static constexpr size_t MaxKeys = 512;
        static constexpr size_t MaxMouseButtons = static_cast<size_t>(MouseButton::Count);

        std::array<bool, MaxKeys> keys{};
        std::array<bool, MaxMouseButtons> mouseButtons{};

        float mouseX = 0.0f;
        float mouseY = 0.0f;
        float mouseDeltaX = 0.0f;
        float mouseDeltaY = 0.0f;
        bool  firstMouse = true;
        bool  hasFocus = true;

        bool IsKeyDown(KeyCode key) const noexcept
        {
            const auto idx = static_cast<size_t>(key);
            return idx < MaxKeys && keys[idx];
        }

        bool IsMouseDown(MouseButton btn) const noexcept
        {
            const auto idx = static_cast<size_t>(btn);
            return idx < MaxMouseButtons && mouseButtons[idx];
        }

        void ClearAll() noexcept
        {
            keys.fill(false);
            mouseButtons.fill(false);
            mouseDeltaX = 0.0f;
            mouseDeltaY = 0.0f;
            firstMouse = true;
        }

        void BeginFrame() noexcept
        {
            mouseDeltaX = 0.0f;
            mouseDeltaY = 0.0f;
        }
    };
}