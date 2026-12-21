// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// VulkanSampler.h
// Vulkan sampler abstraction

#pragma once

#include <vulkan/vulkan.h>
#include <array>
#include <span>
#include <cstdint>

#include "../core/CoreDefines.h"

namespace vkvw
{
    class Context;

    enum class SamplerType : uint32_t
    {
        PointClamp = 0,
        PointWrap,
        LinearClamp,
        LinearWrap,
        Aniso16xClamp,
        Aniso16xWrap,
        ShadowCompare,
        Count
    };

    class Sampler
    {
    public:
        explicit Sampler(Context& context);
        ~Sampler();

        ENGINE_NON_COPYABLE(Sampler)
        Sampler(Sampler&& other) noexcept;
        Sampler& operator=(Sampler&& other) noexcept;

        ENGINE_NODISCARD VkSampler GetSampler(SamplerType type) const noexcept;

        ENGINE_NODISCARD const std::array<VkSampler, static_cast<size_t>(SamplerType::Count)>&
        GetImmutableSamplers() const noexcept
        {
            return samplers;
        }

        static VkSamplerCreateInfo GetSamplerCreateInfo(SamplerType type, float maxAnisotropy = 16.0f);

    private:
        void CreateSamplers();
        void DestroySamplers() noexcept;

        Context& context;
        std::array<VkSampler, static_cast<size_t>(SamplerType::Count)> samplers{};
    };
} // namespace Engine