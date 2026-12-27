// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// ShaderHotReloader.cpp

#include "vkvw/shader/ShaderHotReloader.h"
#include "vkvw/shader/ShaderCompiler.h"

namespace vkvw
{
    ShaderHotReloader::ShaderHotReloader(std::filesystem::path watchDir,
                                         std::chrono::milliseconds pollInterval,
                                         std::chrono::milliseconds debounce)
        : watchDir(std::move(watchDir)),
          pollInterval(pollInterval),
          debounce(debounce)
    {
        lastTimestamps = SnapshotTimestamps();
        lastHashes = SnapshotHashes(lastTimestamps);
        lastPollTime = std::chrono::steady_clock::now();
    }

    bool ShaderHotReloader::IsShaderExtension(const std::filesystem::path& path)
    {
        const auto ext = path.extension();
        return ext == ".slang" || ext == ".hlsl" || ext == ".glsl" ||
               ext == ".vert"  || ext == ".frag" || ext == ".comp" ||
               ext == ".mesh"  || ext == ".task";
    }

    ShaderHotReloader::TimestampMap ShaderHotReloader::SnapshotTimestamps() const
    {
        TimestampMap result;
        std::error_code ec;

        if (!std::filesystem::exists(watchDir, ec) || ec)
        {
            return result;
        }

        // Go trough directory and get timestamps
        for (const auto& entry : std::filesystem::recursive_directory_iterator(
                 watchDir, std::filesystem::directory_options::skip_permission_denied, ec))
        {
            if (ec) break;
            if (!entry.is_regular_file(ec) || ec)
            {
                ec.clear();
                continue;
            }
            if (!IsShaderExtension(entry.path())) continue;

            const auto writeTime = entry.last_write_time(ec);
            if (!ec)
            {
                result.emplace(entry.path().string(), writeTime);
            }
            ec.clear();
        }

        return result;
    }

    ShaderHotReloader::HashMap ShaderHotReloader::SnapshotHashes(const TimestampMap& timestamps) const
    {
        HashMap result;
        result.reserve(timestamps.size());
        for (const auto& [path, _] : timestamps)
        {
            result.emplace(path, ShaderCompiler::ComputeShaderHash(path));
        }
        return result;
    }

    bool ShaderHotReloader::Poll()
    {
        if (!reloadEnabled)
        {
            return false;
        }

        const auto now = std::chrono::steady_clock::now();
        const bool debounceReady = dirty && (now - lastChangeTime >= debounce);
        if (!debounceReady && (now - lastPollTime < pollInterval))
        {
            return false;
        }
        lastPollTime = now;

        TimestampMap currentTimestamps = SnapshotTimestamps();
        if (currentTimestamps != lastTimestamps)
        {
            lastTimestamps = std::move(currentTimestamps);
            dirty = true;
            lastChangeTime = now;
            return false;
        }

        if (debounceReady)
        {
            dirty = false;
            HashMap currentHashes = SnapshotHashes(lastTimestamps);
            if (currentHashes != lastHashes)
            {
                lastHashes = std::move(currentHashes);
                return true;
            }
        }

        return false;
    }
}