// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// IRenderPass.h
// Base render pass interface

#pragma once
#include <string_view>
#include <vulkan/vulkan.h>
#include "vkvw/core/ViewerContext.h"
#include "vkvw/vulkan/CommandEncoder.h"

namespace vkvw
{
    class IRenderPass
    {
    public:
        virtual ~IRenderPass() = default;

        ENGINE_NODISCARD virtual std::string_view GetName() const = 0;

        virtual void OnAttach(ViewerContext& ctx)
        {
        }

        virtual void OnResize(ViewerContext& ctx, VkExtent2D newExtent)
        {
        }

        virtual void Execute(ICommandEncoder& cmd, ViewerContext& ctx) = 0;

        virtual void OnDetach()
        {
        }

        virtual void OnDrawParams(ViewerContext& ctx) {}

        bool enabled = true;
    };
}
