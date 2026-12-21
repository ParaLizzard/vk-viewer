// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// ViewerContext.h
// Holds non-owning viewer context

#pragma once
#include <vulkan/vulkan_core.h>

namespace vkvw
{
    class Context;
    class PipelineCache;
    class BindlessManager;
    class Sampler;
    class LinearBufferArena;
    class EventDispatcher;
    class Image;

    struct ViewerContext
    {
        Context* context = nullptr;
        PipelineCache* pipelineCache = nullptr;
        BindlessManager* bindless = nullptr;
        Sampler* sampler = nullptr;
        EventDispatcher* events = nullptr;
        LinearBufferArena* frameArena = nullptr;

        VkExtent2D viewportExtent = { 0, 0 };
        VkFormat swapchainFormat = VK_FORMAT_UNDEFINED;
        Image* swapchainImage = nullptr;
        uint32_t frameIndex = 0;
        double deltaTime = 0.0f;
    };
}
