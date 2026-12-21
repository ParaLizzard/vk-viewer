// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// Viewer.cpp

#include "vkvw/core/Viewer.h"

namespace vkvw
{
    Viewer::Viewer(const ViewerConfig& config): window(config.width, config.height)
    {
        bool res = context.Init(window, config.enableValidation);
        ENGINE_VERIFY(res == true, "Could not initialize context");

        input.Initialize(events);

        window.SetEventDispatcher(&events);
        swapchain = std::make_unique<SwapChain>(context,window);
        sampler = std::make_unique<Sampler>(context);
        BindlessConfig resConfig{};
        resConfig.framesInFlight = SwapChain::FRAMES_IN_FLIGHT;
        bindless = std::make_unique<BindlessManager>(context, *sampler, resConfig);
        pipelineCache = std::make_unique<PipelineCache>(context, bindless->GetLayout());
        frameRing = std::make_unique<FrameRing>(context,*bindless);
        lastFrameTime = std::chrono::steady_clock::now();

        viewerContext.context = &context;
        viewerContext.bindless = bindless.get();
        viewerContext.sampler = sampler.get();
        viewerContext.events = &events;
        viewerContext.pipelineCache = pipelineCache.get();
        viewerContext.swapchainFormat = swapchain->GetFormat();
        viewerContext.viewportExtent = swapchain->GetExtent();

        initialized = true;
    }

    Viewer::~Viewer()
    {
        vkDeviceWaitIdle(context.Device());
        for (auto& renderPass : renderPasses)
        {
            renderPass->OnDetach();
        }
        renderPasses.clear();
    }

    void Viewer::AddRenderPass(std::unique_ptr<IRenderPass> pass)
    {
        if (!pass) return;
        if (initialized) pass->OnAttach(viewerContext);
        renderPasses.push_back(std::move(pass));
    }

    void Viewer::Run()
    {
        while (!window.ShouldClose())
        {
            window.PollEvents();
            events.DispatchQueuedEvents();

            auto currentTime = std::chrono::steady_clock::now();
            double dt = std::chrono::duration<double>(currentTime - lastFrameTime).count();
            lastFrameTime = currentTime;

            if (window.GetWidth() == 0 || window.GetHeight() == 0) {
                window.WaitEvents();
                continue;
            }

            RenderFrame(dt);
            
            input.EndFrame();
        }
    }

    void Viewer::RenderFrame(double dt)
    {
        ICommandEncoder* cmd = frameRing->BeginFrame(*swapchain);
        if (cmd == nullptr) return;

        SyncViewerContext(swapchain->GetFrameIndex(), dt);

        for (auto& pass : renderPasses)
        {
            pass->Execute(*cmd ,viewerContext);
        }

        if (!frameRing->EndFrame(*swapchain))
        {
            HandleResize();
        }
    }

    void Viewer::HandleResize()
    {
        viewerContext.viewportExtent = swapchain->GetExtent();
        viewerContext.swapchainFormat = swapchain->GetFormat();

        if (viewerContext.viewportExtent.height == 0 || viewerContext.viewportExtent.width == 0) return;

        for (auto& pass : renderPasses)
        {
            pass->OnResize(viewerContext, viewerContext.viewportExtent);
        }
    }

    void Viewer::SyncViewerContext(uint32_t frameIndex, double deltaTime)
    {
        viewerContext.viewportExtent = swapchain->GetExtent();
        viewerContext.swapchainFormat = swapchain->GetFormat();
        viewerContext.swapchainImage = &swapchain->GetCurrentImage();
        viewerContext.deltaTime = deltaTime;
        viewerContext.frameIndex = frameIndex;
        viewerContext.frameArena = &frameRing->GetUploadArena();
    }
}
