// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// VulkanPipelineCache.h
// Vulkan pipeline and pipeline layout cache

#pragma once
#include <memory>
#include <unordered_map>
#include <vector>
#include <vulkan/vulkan.h>
#include "vkvw/core/CoreDefines.h"
#include <mutex>

namespace vkvw
{
    struct ComputePipelineDesc;
    struct GraphicsPipelineDesc;
    class Context;
    class Pipeline;

    class PipelineCache
    {
    public:
        explicit PipelineCache(Context& device, VkDescriptorSetLayout bindlessLayout = VK_NULL_HANDLE);
        ~PipelineCache();

        ENGINE_NON_COPYABLE(PipelineCache)
        ENGINE_NON_MOVABLE(PipelineCache)

        /**
         *  @brief Builds or finds graphics pipeline abstraction object
         *
         *  @param desc Describe the pipeline parameters and values
         *  @return Pipeline abstraction object
         */
        std::shared_ptr<Pipeline> GetOrCreateGraphicsPipeline(const GraphicsPipelineDesc& desc);

        /**
         *  @brief Builds or finds compute pipeline abstraction object
         *
         *  @param desc Describe the pipeline parameters and values
         *  @return Pipeline abstraction object
         */
        std::shared_ptr<Pipeline> GetOrCreateComputePipeline(const ComputePipelineDesc& desc);

        /**
         *  @brief Reloads all pipelines according to their description
         */
        void ReloadAllShaders();

        // Getters and Setters
        void SetBindlessLayout(VkDescriptorSetLayout layout) noexcept { bindlessLayout = layout; }
        ENGINE_NODISCARD VkDescriptorSetLayout GetBindlessLayout() const noexcept { return bindlessLayout; }
        ENGINE_NODISCARD Context& GetContext() const noexcept { return context; }

    private:
        VkPipelineLayout GetOrCreatePipelineLayout(VkShaderStageFlags pushStageFlags, uint32_t pushConstantSize,
                                                   const std::vector<VkDescriptorSetLayout>& extraSetLayouts);
        VkPipeline BuildGraphicsPipeline(const GraphicsPipelineDesc& desc, VkPipelineLayout pipelineLayout) const;
        VkPipeline BuildComputePipeline(const ComputePipelineDesc& desc, VkPipelineLayout pipelineLayout) const;

        uint64_t HashGraphicsDesc(const GraphicsPipelineDesc& desc) const;
        uint64_t HashComputeDesc(const ComputePipelineDesc& desc) const;

        VkShaderModule CreateShaderModule(const std::string& path) const;
        static std::vector<char> ReadShaderFile(const std::string& path);

        Context& context;
        VkDescriptorSetLayout bindlessLayout = VK_NULL_HANDLE;

        mutable std::mutex cacheMutex;
        std::unordered_map<uint64_t, VkPipelineLayout> layoutMap;
        std::unordered_map<uint64_t, std::shared_ptr<Pipeline>> pipelineMap;
        std::unordered_map<uint64_t, GraphicsPipelineDesc> graphicsDescs;
        std::unordered_map<uint64_t, ComputePipelineDesc> computeDescs;
    };
}