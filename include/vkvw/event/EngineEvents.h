// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// EngineEvents.h
// Defines engine type events

#pragma once
#include "Event.h"

namespace vkvw
{
    /**
     *  @brief Shaders have been scheduled to reload
     */
    class ShaderReloadEvent : public Event
    {
    public:
        ShaderReloadEvent() = default;

        EVENT_CLASS_TYPE(ShaderReloadEvent)
    };

    /**
     *  @brief Plugins have been scheduled to reload
     */
    class PluginReloadEvent : public Event
    {
    public:
        PluginReloadEvent() = default;

        EVENT_CLASS_TYPE(PluginReloadEvent)
    };
} // namespace vkvw
