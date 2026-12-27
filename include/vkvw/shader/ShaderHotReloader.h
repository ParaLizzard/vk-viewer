// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// ShaderHotReloader.h
// Monitors shader runtime compilation schedule

#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>

namespace vkvw
{
    class ShaderHotReloader
    {
    public:
        explicit ShaderHotReloader(std::filesystem::path watchDir,
                                   std::chrono::milliseconds pollInterval = std::chrono::milliseconds(300),
                                   std::chrono::milliseconds debounce = std::chrono::milliseconds(100));

        /**
         *  @brief Whether its time to compile shaders
         *
         *  @return Returns true when at least one shader file changed and debounce elapsed
         */
        bool Poll();

        // Setters
        void SetEnabled(bool enabled) {reloadEnabled = enabled;}
        void SetPollInterval(std::chrono::milliseconds interval) {pollInterval = interval;}
    private:
        using TimestampMap = std::unordered_map<std::string, std::filesystem::file_time_type>;
        using HashMap = std::unordered_map<std::string, uint64_t>;

        static bool IsShaderExtension(const std::filesystem::path& path);
        TimestampMap SnapshotTimestamps() const;
        HashMap SnapshotHashes(const TimestampMap& timestamps) const;

        std::filesystem::path watchDir;
        std::chrono::milliseconds pollInterval;
        std::chrono::milliseconds debounce;

        std::chrono::steady_clock::time_point lastPollTime{};
        std::chrono::steady_clock::time_point lastChangeTime{};
        bool dirty = false;
        bool reloadEnabled = true;

        TimestampMap lastTimestamps;
        HashMap lastHashes;
    };
}