// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// Viewer.h
// Top-level host owning core RHI subsystems, event/input routing, and render passes

#pragma once

#include "vkvw/core/CoreDefines.h"
#include "vkvw/core/ViewerContext.h"
#include "vkvw/core/Window.h"
#include "vkvw/event/EngineEvents.h"
#include "vkvw/event/EventDispatcher.h"
#include "vkvw/event/KeyEvents.h"
#include "vkvw/input/Input.h"
#include "vkvw/render/IRenderPass.h"
#include "vkvw/shader/ShaderHotReloader.h"
#include "vkvw/vulkan/Context.h"
#include "vkvw/vulkan/FrameRing.h"
#include "vkvw/vulkan/VulkanBindlessManager.h"
#include "vkvw/vulkan/VulkanPipelineCache.h"
#include "vkvw/vulkan/VulkanSampler.h"
#include "vkvw/vulkan/VulkanSwapchain.h"

#include <vulkan/vulkan.h>

#include <chrono>
#include <memory>
#include <string>
#include <vector>

namespace vkvw
{
    struct ViewerConfig
    {
        int width = 1280;
        int height = 720;
        std::string title = "Vulkan Viewer";
        bool enableValidation = true;
        bool hotReloadShaders = true;
    };

    class Viewer
    {
    public:
        explicit Viewer(const ViewerConfig& config = {});
        ~Viewer();

        ENGINE_NON_COPYABLE(Viewer);

        /**
         * @brief Registers a render pass and attaches it to the active viewer context
         */
        void AddRenderPass(std::unique_ptr<IRenderPass> pass);

        /**
         * @brief Runs the main window/render loop until the window closes
         */
        void Run();
        void SetFramesInFlight(uint32_t framesInFlight);

        ENGINE_NODISCARD ViewerContext& GetContext() noexcept { return viewerContext; }
        ENGINE_NODISCARD Input& GetInput() noexcept { return input; }
        ENGINE_NODISCARD EventDispatcher& GetEvents() noexcept { return events; }
        ENGINE_NODISCARD Window& GetWindow() noexcept { return window; }

    private:
        void RenderFrame(double dt);
        void HandleResize();
        void SyncViewerContext(uint32_t frameIndex, double deltaTime);

        // Core OS / input / event systems (destroyed last)
        EventDispatcher events;
        Input input;
        Window window;

        // Core Vulkan RHI (declaration order = init order; reverse = destruction order)
        Context context;
        std::unique_ptr<SwapChain> swapchain;
        std::unique_ptr<Sampler> sampler;
        std::unique_ptr<BindlessManager> bindless;
        std::unique_ptr<PipelineCache> pipelineCache;
        std::unique_ptr<FrameRing> frameRing;

        // Non-owning service bundle passed into passes
        ViewerContext viewerContext{};

        std::unique_ptr<ShaderHotReloader> shaderReloader;
        std::vector<ScopedSubscription> engineSubscriptions;

        // Owned passes (destroyed before RHI resources)
        std::vector<std::unique_ptr<IRenderPass>> renderPasses;

        std::chrono::steady_clock::time_point lastFrameTime{};
        bool initialized = false;
    };
} // namespace vkvw
