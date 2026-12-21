// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// Input.cpp

#include "vkvw/input/Input.h"

#include <algorithm>
#include <cmath>
#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include "vkvw/core/Log.h"

namespace vkvw
{
    namespace
    {
        glm::vec2 ApplyScaledRadialDeadzone(glm::vec2 rawStick, float deadzoneMin = 0.15f, float deadzoneMax = 0.95f)
        {
            const float magnitude = glm::length(rawStick);
            if (magnitude < 1e-5f || magnitude < deadzoneMin)
            {
                return glm::vec2(0.0f);
            }

            const float scaledMagnitude = std::clamp((magnitude - deadzoneMin) / (deadzoneMax - deadzoneMin), 0.0f, 1.0f);
            return (rawStick / magnitude) * scaledMagnitude;
        }
    }

    void Input::Initialize(EventDispatcher& eventDispatcher)
    {
        Shutdown();

        subscriptions.push_back(eventDispatcher.SubscribeScoped<KeyPressedEvent>([this](KeyPressedEvent& e) { OnKeyPressed(e); }));
        subscriptions.push_back(eventDispatcher.SubscribeScoped<KeyReleasedEvent>([this](KeyReleasedEvent& e) { OnKeyReleased(e); }));
        subscriptions.push_back(eventDispatcher.SubscribeScoped<MouseButtonPressedEvent>([this](MouseButtonPressedEvent& e) { OnMouseButtonPressed(e); }));
        subscriptions.push_back(eventDispatcher.SubscribeScoped<MouseButtonReleasedEvent>([this](MouseButtonReleasedEvent& e) { OnMouseButtonReleased(e); }));
        subscriptions.push_back(eventDispatcher.SubscribeScoped<MouseMovedEvent>([this](MouseMovedEvent& e) { OnMouseMoved(e); }));
        subscriptions.push_back(eventDispatcher.SubscribeScoped<MouseScrolledEvent>([this](MouseScrolledEvent& e) { OnMouseScrolled(e); }));
        subscriptions.push_back(eventDispatcher.SubscribeScoped<MouseRawDeltaEvent>([this](MouseRawDeltaEvent& e) { OnMouseRawDelta(e); }));
        subscriptions.push_back(eventDispatcher.SubscribeScoped<WindowFocusEvent>([this](WindowFocusEvent& e) { OnWindowFocus(e); }));

        PushContext("DefaultContext", false);
        ClearAllState();
        hasFocus = true;
    }

    void Input::Shutdown()
    {
        subscriptions.clear();
        contextStack.clear();
        ClearAllState();
    }

    void Input::EndFrame()
    {
        previousKeys = currentKeys;
        previousMouseButtons = currentMouseButtons;
        justPressedKeys.reset();
        justReleasedKeys.reset();
        justPressedMouseButtons.reset();
        justReleasedMouseButtons.reset();
        mouseDelta = { 0.0f, 0.0f };
        mouseScroll = 0.0f;
    }

    void Input::PushContext(std::string_view name, bool blockLower)
    {
        InputContext ctx;
        ctx.name = name;
        ctx.blockLowerContexts = blockLower;
        contextStack.push_back(std::move(ctx));
    }

    void Input::PopContext()
    {
        if (contextStack.size() > 1)
        {
            contextStack.pop_back();
        }
    }

    std::string_view Input::GetCurrentContextName() const noexcept
    {
        if (contextStack.empty()) return {};
        return contextStack.back().name;
    }

    void Input::BindAction(std::string_view actionName, const ActionBinding& binding)
    {
        if (!contextStack.empty())
        {
            contextStack.back().actionBindings[std::string(actionName)] = binding;
        }
        else
        {
            LOG_ERROR("Input", "Cannot bind action in empty context");
        }
    }

    void Input::BindAxis(std::string_view axisName, const AxisBinding& binding)
    {
        if (!contextStack.empty())
        {
            contextStack.back().axisBindings[std::string(axisName)] = binding;
        }
        else
        {
            LOG_ERROR("Input", "Cannot bind axis in empty context");
        }
    }

    bool Input::IsActionTriggered(std::string_view actionName) const
    {
        for (auto it = contextStack.rbegin(); it != contextStack.rend(); ++it)
        {
            const auto& ctx = *it;
            auto itFound = ctx.actionBindings.find(actionName);
            if (itFound != ctx.actionBindings.end())
            {
                const auto& binding = itFound->second;

                if (binding.modifierKey != KeyCode::Unknown && !IsKeyPressed(binding.modifierKey))
                {
                    return false;
                }

                auto isKeyActive = [this, type = binding.triggerType](KeyCode key) -> bool {
                    switch (type)
                    {
                    case TriggerType::Pressed:      return IsKeyPressed(key);
                    case TriggerType::JustPressed:  return IsKeyJustPressed(key);
                    case TriggerType::JustReleased: return IsKeyJustReleased(key);
                    default:                        return IsKeyPressed(key);
                    }
                };

                auto isMouseActive = [this, type = binding.triggerType](MouseButton btn) -> bool {
                    switch (type)
                    {
                    case TriggerType::Pressed:      return IsMouseButtonPressed(btn);
                    case TriggerType::JustPressed:  return IsMouseButtonJustPressed(btn);
                    case TriggerType::JustReleased: return IsMouseButtonJustReleased(btn);
                    default:                        return IsMouseButtonPressed(btn);
                    }
                };

                if (binding.primaryKey != KeyCode::Unknown && isKeyActive(binding.primaryKey))
                {
                    return true;
                }

                for (KeyCode key : binding.keys)
                {
                    if (isKeyActive(key)) return true;
                }

                for (MouseButton btn : binding.mouseButtons)
                {
                    if (isMouseActive(btn)) return true;
                }

                return false;
            }

            if (ctx.blockLowerContexts) break;
        }

        return false;
    }

    float Input::GetAxis(std::string_view axisName) const
    {
        for (auto it = contextStack.rbegin(); it != contextStack.rend(); ++it)
        {
            const auto& ctx = *it;
            auto itFound = ctx.axisBindings.find(axisName);
            if (itFound != ctx.axisBindings.end())
            {
                const auto& axis = itFound->second;
                float value = 0.0f;

                for (const auto& key : axis.keyScales)
                {
                    if (IsKeyPressed(key.key)) value += key.scale;
                }

                if (axis.positiveKey != KeyCode::Unknown && IsKeyPressed(axis.positiveKey))
                {
                    value += axis.scale;
                }
                if (axis.negativeKey != KeyCode::Unknown && IsKeyPressed(axis.negativeKey))
                {
                    value -= axis.scale;
                }

                const float mouseFactor = axis.sensitivity * (axis.invert ? -1.0f : 1.0f);
                if (axis.useMouseDeltaX) value += mouseDelta.x * mouseFactor;
                if (axis.useMouseDeltaY) value += mouseDelta.y * mouseFactor;

                if (axis.gamepadAxis != GamepadAxis::Count)
                {
                    if (std::abs(value) < axis.deadzone)
                    {
                        value = 0.0f;
                    }
                    else
                    {
                        const float sign = (value > 0.0f) ? 1.0f : -1.0f;
                        value = sign * ((std::abs(value) - axis.deadzone) / (1.0f - axis.deadzone));
                    }
                }

                if (!axis.useMouseDeltaX && !axis.useMouseDeltaY)
                {
                    value = glm::clamp(value, -1.0f, 1.0f);
                }

                return value;
            }

            if (ctx.blockLowerContexts) break;
        }

        return 0.0f;
    }

    glm::vec2 Input::GetVector2D(std::string_view axisX, std::string_view axisY) const
    {
        glm::vec2 v(GetAxis(axisX), GetAxis(axisY));
        v = ApplyScaledRadialDeadzone(v);

        const float lengthSq = glm::dot(v, v);
        if (lengthSq > 1.0f)
        {
            v /= std::sqrt(lengthSq);
        }
        return v;
    }

    void Input::ClearAllState() noexcept
    {
        currentKeys.reset();
        previousKeys.reset();
        justPressedKeys.reset();
        justReleasedKeys.reset();
        currentMouseButtons.reset();
        previousMouseButtons.reset();
        justPressedMouseButtons.reset();
        justReleasedMouseButtons.reset();
        mouseDelta = { 0.0f, 0.0f };
        mouseScroll = 0.0f;
        firstMouse = true;
    }

    void Input::OnKeyPressed(KeyPressedEvent& e)
    {
        const size_t key = static_cast<size_t>(e.GetKeyCode());
        if (key >= currentKeys.size()) return;

        if (!e.IsRepeat() && !currentKeys.test(key))
        {
            justPressedKeys.set(key, true);
        }
        currentKeys.set(key, true);
    }

    void Input::OnKeyReleased(KeyReleasedEvent& e)
    {
        const size_t key = static_cast<size_t>(e.GetKeyCode());
        if (key >= currentKeys.size()) return;

        if (currentKeys.test(key))
        {
            justReleasedKeys.set(key, true);
        }
        currentKeys.set(key, false);
    }

    void Input::OnMouseButtonPressed(MouseButtonPressedEvent& e)
    {
        const size_t btn = static_cast<size_t>(e.GetMouseButton());
        if (btn >= currentMouseButtons.size()) return;

        if (!currentMouseButtons.test(btn))
        {
            justPressedMouseButtons.set(btn, true);
        }
        currentMouseButtons.set(btn, true);
    }

    void Input::OnMouseButtonReleased(MouseButtonReleasedEvent& e)
    {
        const size_t btn = static_cast<size_t>(e.GetMouseButton());
        if (btn >= currentMouseButtons.size()) return;

        if (currentMouseButtons.test(btn))
        {
            justReleasedMouseButtons.set(btn, true);
        }
        currentMouseButtons.set(btn, false);
    }

    void Input::OnMouseMoved(MouseMovedEvent& e)
    {
        const glm::vec2 newPos{ e.GetX(), e.GetY() };
        if (firstMouse)
        {
            mousePosition = newPos;
            firstMouse = false;
            return;
        }
        mousePosition = newPos;
    }

    void Input::OnMouseScrolled(MouseScrolledEvent& e)
    {
        mouseScroll += e.GetOffsetY();
    }

    void Input::OnMouseRawDelta(MouseRawDeltaEvent& e)
    {
        if (firstMouse)
        {
            firstMouse = false;
            return;
        }
        mouseDelta.x += e.GetDeltaX();
        mouseDelta.y += e.GetDeltaY();
    }

    void Input::OnWindowFocus(WindowFocusEvent& e)
    {
        hasFocus = e.IsFocused();
        if (!hasFocus)
        {
            ClearAllState();
        }
        else
        {
            firstMouse = true;
        }
    }
} // namespace vkvw