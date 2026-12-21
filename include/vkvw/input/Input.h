// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// Input.h
// Defines base input class handler

#pragma once
#include "../event/EventDispatcher.h"
#include "InputCodes.h"
#include "ActionMapping.h"
#include "../event/KeyEvents.h"
#include "vkvw/event/MouseEvents.h"
#include "vkvw/event/WindowEvents.h"
#include <bitset>
#include <glm/vec2.hpp>
#include <vector>
#include <string>
#include <string_view>

namespace vkvw
{
    class Input
    {
    public:
        Input() = default;
        ~Input() { Shutdown(); }

        ENGINE_NON_COPYABLE(Input);

        void Initialize(EventDispatcher& eventDispatcher);
        void Shutdown();

        void EndFrame();

        void ResetMouseDelta() noexcept
        {
            mouseDelta = { 0.0f, 0.0f };
            firstMouse = true;
        }

        // Context stack
        void PushContext(std::string_view name, bool blockLower = true);
        void PopContext();
        ENGINE_NODISCARD std::string_view GetCurrentContextName() const noexcept;

        // Direct state queries
        ENGINE_NODISCARD bool IsKeyPressed(KeyCode key) const noexcept
        {
            const size_t idx = static_cast<size_t>(key);
            return idx < currentKeys.size() && currentKeys.test(idx);
        }

        ENGINE_NODISCARD bool IsKeyJustPressed(KeyCode key) const noexcept
        {
            const size_t idx = static_cast<size_t>(key);
            if (idx >= currentKeys.size()) return false;
            return justPressedKeys.test(idx) || (currentKeys.test(idx) && !previousKeys.test(idx));
        }

        ENGINE_NODISCARD bool IsKeyJustReleased(KeyCode key) const noexcept
        {
            const size_t idx = static_cast<size_t>(key);
            if (idx >= currentKeys.size()) return false;
            return justReleasedKeys.test(idx) || (!currentKeys.test(idx) && previousKeys.test(idx));
        }

        ENGINE_NODISCARD bool IsMouseButtonPressed(MouseButton button) const noexcept
        {
            const size_t idx = static_cast<size_t>(button);
            return idx < currentMouseButtons.size() && currentMouseButtons.test(idx);
        }

        ENGINE_NODISCARD bool IsMouseButtonJustPressed(MouseButton button) const noexcept
        {
            const size_t idx = static_cast<size_t>(button);
            if (idx >= currentMouseButtons.size()) return false;
            return justPressedMouseButtons.test(idx) || (
                       currentMouseButtons.test(idx) && !previousMouseButtons.test(idx));
        }

        ENGINE_NODISCARD bool IsMouseButtonJustReleased(MouseButton button) const noexcept
        {
            const size_t idx = static_cast<size_t>(button);
            if (idx >= currentMouseButtons.size()) return false;
            return justReleasedMouseButtons.test(idx) || (
                       !currentMouseButtons.test(idx) && previousMouseButtons.test(idx));
        }

        ENGINE_NODISCARD glm::vec2 GetMousePosition() const noexcept { return mousePosition; }
        ENGINE_NODISCARD glm::vec2 GetMouseDelta() const noexcept { return mouseDelta; }
        ENGINE_NODISCARD float GetMouseScrollDelta() const noexcept { return mouseScroll; }
        ENGINE_NODISCARD bool HasFocus() const noexcept { return hasFocus; }

        // Action / axis mapping
        void BindAction(std::string_view actionName, const ActionBinding& binding);
        void BindAxis(std::string_view axisName, const AxisBinding& binding);

        ENGINE_NODISCARD bool IsActionTriggered(std::string_view actionName) const;
        ENGINE_NODISCARD float GetAxis(std::string_view axisName) const;
        ENGINE_NODISCARD glm::vec2 GetVector2D(std::string_view axisX, std::string_view axisY) const;

    private:
        void ClearAllState() noexcept;

        void OnKeyPressed(KeyPressedEvent& e);
        void OnKeyReleased(KeyReleasedEvent& e);
        void OnMouseButtonPressed(MouseButtonPressedEvent& e);
        void OnMouseButtonReleased(MouseButtonReleasedEvent& e);
        void OnMouseMoved(MouseMovedEvent& e);
        void OnMouseScrolled(MouseScrolledEvent& e);
        void OnMouseRawDelta(MouseRawDeltaEvent& e);
        void OnWindowFocus(WindowFocusEvent& e);

        std::bitset<512> currentKeys{};
        std::bitset<512> previousKeys{};
        std::bitset<512> justPressedKeys{};
        std::bitset<512> justReleasedKeys{};

        std::bitset<16> currentMouseButtons{};
        std::bitset<16> previousMouseButtons{};
        std::bitset<16> justPressedMouseButtons{};
        std::bitset<16> justReleasedMouseButtons{};

        glm::vec2 mousePosition{ 0.0f, 0.0f };
        glm::vec2 mouseDelta{ 0.0f, 0.0f };
        float mouseScroll = 0.0f;
        bool firstMouse = true;
        bool hasFocus = true;

        std::vector<InputContext> contextStack;
        std::vector<ScopedSubscription> subscriptions;
    };
} // namespace vkvw
