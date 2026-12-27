// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// EngineEvents.h
// Defines engine type events

#pragma once
#include "Event.h"
#include <string>
#include <unordered_map>
#include <vulkan/vulkan_core.h>

namespace vkvw
{
    struct ShaderReloadEntry
    {
        std::string path;
        VkShaderStageFlags stages = 0;
        float compileMs = 0.0f;
        uint32_t warningCount = 0;
        uint32_t errorCount = 0;
        std::string diagnostics;
        bool succeeded = true;
    };

    struct ShaderReloadSummary
    {
        std::unordered_map<std::string, ShaderReloadEntry> shaders;
        uint32_t reloadedCount = 0;
        uint32_t failedCount = 0;
    };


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

    /**
     *  @brief Shader hot reloader sent reload summary
     */
    class ShaderReloadSummaryEvent : public Event
    {
    public:
        explicit ShaderReloadSummaryEvent(ShaderReloadSummary summary) : summary(std::move(summary)) {}

        ENGINE_NODISCARD const ShaderReloadSummary& GetSummary() const noexcept { return summary; }

        EVENT_CLASS_TYPE(ShaderReloadSummaryEvent)
    private:
        ShaderReloadSummary summary{};
    };
} // namespace vkvw
