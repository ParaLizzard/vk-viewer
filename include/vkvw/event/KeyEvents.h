// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// KeyEvents.h
// Defines all keyboard events

#pragma once
#include "Event.h"
#include "vkvw/input/InputCodes.h"

namespace vkvw
{
    /**
     *  @brief Any mouse key has been activated
     */
    class KeyEvent : public Event
    {
    public:
        ENGINE_NODISCARD KeyCode GetKeyCode() const noexcept { return keyCode; }

    protected:
        explicit KeyEvent(KeyCode code)
            : keyCode(code)
        {
        }

        KeyCode keyCode;
    };

    /**
     *  @brief Mouse button has been pressed
     */
    class KeyPressedEvent : public KeyEvent
    {
    public:
        explicit KeyPressedEvent(KeyCode code, bool isRepeat = false)
            : KeyEvent(code),
              repeat(isRepeat)
        {
        }

        ENGINE_NODISCARD bool IsRepeat() const noexcept { return repeat; }

        EVENT_CLASS_TYPE(KeyPressed)

    private:
        bool repeat = false;
    };

    /**
     *  @brief Mouse button has been released
     */
    class KeyReleasedEvent : public KeyEvent
    {
    public:
        explicit KeyReleasedEvent(KeyCode code)
            : KeyEvent(code)
        {
        }

        EVENT_CLASS_TYPE(KeyReleased)
    };

    /**
     *  @brief Mouse button has been used
     */
    class KeyTypedEvent : public Event
    {
    public:
        explicit KeyTypedEvent(uint32_t charCode)
            : character(charCode)
        {
        }

        ENGINE_NODISCARD uint32_t GetCharacter() const noexcept { return character; }

        EVENT_CLASS_TYPE(KeyTyped)

    private:
        uint32_t character;
    };

} // namespace Engine
