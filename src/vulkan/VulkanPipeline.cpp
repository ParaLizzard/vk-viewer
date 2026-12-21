// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// VulkanPipeline.cpp

#include "../../include/vkvw/vulkan/VulkanPipeline.h"

#include "vkvw/core/Assert.h"

namespace vkvw
{
    Pipeline::Pipeline(Context& context, VkPipeline pipeline, VkPipelineLayout layout, VkPipelineBindPoint bindPoint)
        : context(context),
          pipeline(pipeline),
          layout(layout),
          bindPoint(bindPoint)
    {
    }

    Pipeline::~Pipeline()
    {
        if (pipeline != VK_NULL_HANDLE)
        {
            vkDestroyPipeline(context.Device(), pipeline, nullptr);
            pipeline = VK_NULL_HANDLE;
        }
    }

    Pipeline::Pipeline(Pipeline&& other) noexcept
        : context(other.context),
          pipeline(other.pipeline),
          layout(other.layout),
          bindPoint(other.bindPoint)
    {
        other.pipeline = VK_NULL_HANDLE;
        other.layout = VK_NULL_HANDLE;
    }

    Pipeline& Pipeline::operator=(Pipeline&& other) noexcept
    {
        if (this != &other)
        {
            ENGINE_ASSERT(&context == &other.context, "Cannot move-assign VulkanPipeline between different Context!");

            if (pipeline != VK_NULL_HANDLE)
            {
                vkDestroyPipeline(context.Device(), pipeline, nullptr);
            }

            pipeline = other.pipeline;
            layout = other.layout;
            bindPoint = other.bindPoint;

            other.pipeline = VK_NULL_HANDLE;
            other.layout = VK_NULL_HANDLE;
        }
        return *this;
    }

    void Pipeline::ReplacePipeline(VkPipeline newPipeline)
    {
        if (newPipeline == VK_NULL_HANDLE || newPipeline == pipeline)
        {
            return;
        }
        if (pipeline != VK_NULL_HANDLE)
        {
            vkDestroyPipeline(context.Device(), pipeline, nullptr);
        }
        pipeline = newPipeline;
    }
}