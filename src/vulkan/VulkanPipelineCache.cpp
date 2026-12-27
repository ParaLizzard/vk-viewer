// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// VulkanPipelineCache.cpp

#include "vkvw/vulkan/VulkanPipelineCache.h"
#include "vkvw/core/Hash.h"
#include "vkvw/vulkan/VulkanPipeline.h"
#include "vkvw/shader/ShaderCompiler.h"

#include <filesystem>
#include <fstream>
#include <sstream>

#include "vkvw/core/Assert.h"
#include "vkvw/vulkan/Context.h"
#include <memory>
#include <array>
#include <vector>

namespace vkvw
{
    namespace
    {
        bool IsSpirvPath(const std::string& path)
        {
            return std::filesystem::path(path).extension() == ".spv";
        }

        ShaderStage ToShaderStage(VkShaderStageFlagBits stage)
        {
            switch (stage)
            {
                case VK_SHADER_STAGE_VERTEX_BIT:   return ShaderStage::Vertex;
                case VK_SHADER_STAGE_FRAGMENT_BIT: return ShaderStage::Fragment;
                case VK_SHADER_STAGE_COMPUTE_BIT:  return ShaderStage::Compute;
                case VK_SHADER_STAGE_TASK_BIT_EXT: return ShaderStage::Task;
                case VK_SHADER_STAGE_MESH_BIT_EXT: return ShaderStage::Mesh;
                default:
                    ENGINE_VERIFY(false, "Unsupported shader stage: {}", static_cast<uint32_t>(stage));
                    return ShaderStage::Fragment;
            }
        }

        void CountDiagnostics(const std::string& text, uint32_t& warnings, uint32_t& errors)
        {
            std::istringstream stream(text);
            std::string line;
            while (std::getline(stream, line))
            {
                if (line.find("error[") != std::string::npos ||
                    line.find("error:") != std::string::npos ||
                    line.find("): error ") != std::string::npos)
                {
                    ++errors;
                }
                else if (line.find("warning[") != std::string::npos ||
                         line.find("warning:") != std::string::npos ||
                         line.find("): warning ") != std::string::npos)
                {
                    ++warnings;
                }
            }
        }

        std::filesystem::path ResolveSourceShaderPath(const std::string& path)
        {
            std::filesystem::path p(path);
            if (std::filesystem::exists(p)) return p;

#ifdef VKVW_SHADER_SOURCE_DIR
            std::filesystem::path sourceRoot(VKVW_SHADER_SOURCE_DIR);
            if (p.is_relative())
            {
                std::filesystem::path candidate = sourceRoot / p;
                if (std::filesystem::exists(candidate)) return candidate;

                // Handle paths that already start with "shaders/"
                candidate = sourceRoot / p.filename();
                if (std::filesystem::exists(candidate)) return candidate;
            }
#endif
            return p;
        }
    }

    struct PackedSpecialization
    {
        std::vector<VkSpecializationMapEntry> entries;
        std::vector<std::byte> data;
        VkSpecializationInfo info{};

        // Packs vector of specialization constants into single vulkan struct
        const VkSpecializationInfo* Pack(const std::vector<SpecializationConstant>& constants)
        {
            if (constants.empty()) return nullptr;

            entries.reserve(constants.size());
            for (const auto& c : constants)
            {
                auto offset = static_cast<uint32_t>(data.size());
                data.resize(offset + c.size);
                std::memcpy(data.data() + offset, &c.rawValue, c.size);
                entries.push_back({.constantID = c.id, .offset = offset, .size = c.size});
            }

            info = {
                .mapEntryCount = static_cast<uint32_t>(entries.size()),
                .pMapEntries = entries.data(),
                .dataSize = data.size(),
                .pData = data.data()
            };
            return &info;
        }
    };

    PipelineCache::PipelineCache(Context& context, VkDescriptorSetLayout bindlessLayout)
        : context(context), bindlessLayout(bindlessLayout)
    {
    }

    PipelineCache::~PipelineCache()
    {
        pipelineMap.clear();

        for (auto& [hash, layout] : layoutMap)
        {
            if (layout != VK_NULL_HANDLE)
            {
                vkDestroyPipelineLayout(context.Device(), layout, nullptr);
            }
        }
        layoutMap.clear();
    }

    VkPipelineLayout PipelineCache::GetOrCreatePipelineLayout(VkShaderStageFlags pushStageFlags,
                                                              uint32_t pushConstantSize,
                                                              const std::vector<VkDescriptorSetLayout>& extraSetLayouts)
    {
        ENGINE_VERIFY(pushConstantSize <= context.GetCapabilities().maxPushConstantSize,
                      "Requested pushConstantSize ({}) exceeds device limit ({})",
                      pushConstantSize,
                      context.GetCapabilities().maxPushConstantSize);

        // Try finding existing layout
        uint64_t layoutHash = reinterpret_cast<uintptr_t>(bindlessLayout);
        HashCombine(layoutHash, extraSetLayouts.size());
        for (VkDescriptorSetLayout setLayout : extraSetLayouts)
        {
            HashCombine(layoutHash, reinterpret_cast<uintptr_t>(setLayout));
        }
        HashCombine(layoutHash, static_cast<uint32_t>(pushStageFlags));
        HashCombine(layoutHash, pushConstantSize);

        auto it = layoutMap.find(layoutHash);
        if (it != layoutMap.end())
        {
            return it->second;
        }

        VkPushConstantRange pushRange{
            .stageFlags = pushStageFlags,
            .offset = 0,
            .size = pushConstantSize
        };

        std::vector<VkDescriptorSetLayout> setLayouts;
        setLayouts.reserve((bindlessLayout != VK_NULL_HANDLE ? 1 : 0) + extraSetLayouts.size());
        if (bindlessLayout != VK_NULL_HANDLE)
        {
            setLayouts.push_back(bindlessLayout);
        }
        for (VkDescriptorSetLayout setLayout : extraSetLayouts)
        {
            ENGINE_ASSERT(setLayout != VK_NULL_HANDLE, "Extra descriptor set layout must not be VK_NULL_HANDLE");
            setLayouts.push_back(setLayout);
        }

        VkPipelineLayoutCreateInfo layoutInfo{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .setLayoutCount = static_cast<uint32_t>(setLayouts.size()),
            .pSetLayouts = setLayouts.empty() ? nullptr : setLayouts.data(),
            .pushConstantRangeCount = pushConstantSize > 0 ? 1u : 0u,
            .pPushConstantRanges = pushConstantSize > 0 ? &pushRange : nullptr
        };

        VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
        VkResult res = vkCreatePipelineLayout(context.Device(), &layoutInfo, nullptr, &pipelineLayout);
        ENGINE_VERIFY(res == VK_SUCCESS, "Failed to create VkPipelineLayout!");

        layoutMap[layoutHash] = pipelineLayout;
        return pipelineLayout;
    }

    std::shared_ptr<Pipeline> PipelineCache::GetOrCreateGraphicsPipeline(const GraphicsPipelineDesc& desc)
    {
        std::lock_guard<std::mutex> lock(cacheMutex);

        // Try to find the same pipeline
        uint64_t hash = HashGraphicsDesc(desc);
        auto it = pipelineMap.find(hash);
        if (it != pipelineMap.end())
        {
            return it->second;
        }

        VkShaderStageFlags pushStageFlags = VK_SHADER_STAGE_ALL_GRAPHICS;
        if (context.GetCapabilities().meshShaders)
        {
            pushStageFlags |= VK_SHADER_STAGE_TASK_BIT_EXT | VK_SHADER_STAGE_MESH_BIT_EXT;
        }

        VkPipelineLayout pipelineLayout = GetOrCreatePipelineLayout(pushStageFlags, desc.pushConstantSize,
                                                                    desc.descriptorSetLayouts);
        VkPipeline pipeline = BuildGraphicsPipeline(desc, pipelineLayout);
        ENGINE_VERIFY(pipeline != VK_NULL_HANDLE, "Failed to create graphics pipeline for: {}", desc.debugName);

        auto pso = std::make_shared<Pipeline>(context, pipeline, pipelineLayout, VK_PIPELINE_BIND_POINT_GRAPHICS);
        pipelineMap[hash] = pso;
        graphicsDescs[hash] = desc;
        return pso;
    }

    std::shared_ptr<Pipeline> PipelineCache::GetOrCreateComputePipeline(const ComputePipelineDesc& desc)
    {
        std::lock_guard<std::mutex> lock(cacheMutex);

        // Try to find the same pipeline
        uint64_t hash = HashComputeDesc(desc);
        auto it = pipelineMap.find(hash);
        if (it != pipelineMap.end())
        {
            return it->second;
        }

        VkPipelineLayout pipelineLayout = GetOrCreatePipelineLayout(VK_SHADER_STAGE_COMPUTE_BIT, desc.pushConstantSize,
                                                                    desc.descriptorSetLayouts);
        VkPipeline pipeline = BuildComputePipeline(desc, pipelineLayout);
        ENGINE_VERIFY(pipeline != VK_NULL_HANDLE, "Failed to create compute pipeline for: {}", desc.debugName);

        auto pso = std::make_shared<Pipeline>(context, pipeline, pipelineLayout, VK_PIPELINE_BIND_POINT_COMPUTE);
        pipelineMap[hash] = pso;
        computeDescs[hash] = desc;
        return pso;
    }

    size_t PipelineCache::ShaderModuleKeyHash::operator()(const ShaderModuleKey& key) const noexcept
    {
        uint64_t hash = Hash64(key.path);
        HashCombine(hash, static_cast<uint32_t>(key.stage));
        HashCombine(hash, Hash64(key.entryPoint));
        return static_cast<size_t>(hash);
    }

    ShaderReloadSummary PipelineCache::GetStats() const
    {
        std::lock_guard<std::mutex> lock(cacheMutex);
        return shadersStats;
    }

    std::vector<ShaderReloadEntry> PipelineCache::GetTrackedShaders() const
    {
        std::lock_guard<std::mutex> lock(cacheMutex);
        std::vector<ShaderReloadEntry> tracked;
        tracked.reserve(shadersStats.shaders.size());
        for (const auto& [key, entry] : shadersStats.shaders)
        {
            tracked.push_back(entry);
        }
        return tracked;
    }

    VkPipeline PipelineCache::BuildGraphicsPipeline(const GraphicsPipelineDesc& desc,
                                                    VkPipelineLayout pipelineLayout,
                                                    ShaderModuleCache* moduleCache)
    {
        std::vector<VkPipelineShaderStageCreateInfo> stages;
        std::vector<VkShaderModule> modulesToDestroy;
        stages.reserve(desc.shaderStages.size());

        auto DestroyModules = [&]()
        {
            for (VkShaderModule mod : modulesToDestroy)
            {
                vkDestroyShaderModule(context.Device(), mod, nullptr);
            }
        };


        PackedSpecialization packedSpec;
        const VkSpecializationInfo* specInfo = packedSpec.Pack(desc.specializationConstants);

        bool hasMeshShader = false;
        for (const auto& stageDesc : desc.shaderStages)
        {
            if (stageDesc.stage == VK_SHADER_STAGE_TASK_BIT_EXT || stageDesc.stage == VK_SHADER_STAGE_MESH_BIT_EXT)
            {
                hasMeshShader = true;
            }
            if (stageDesc.path.empty())
            {
                DestroyModules();
                LOG_ERROR("VulkanPipelineCache", "Empty shader path in graphics pipeline: {}", desc.debugName);
                return VK_NULL_HANDLE;
            }

            const char* entryName = stageDesc.entryPoint.empty() ? "main" : stageDesc.entryPoint.c_str();
            VkShaderModule module = CreateShaderModule(stageDesc.path, stageDesc.stage, entryName, moduleCache);
            if (module == VK_NULL_HANDLE)
            {
                DestroyModules();
                LOG_ERROR("VulkanPipelineCache", "Failed to load shader stage for graphics pipeline: {}",
                          desc.debugName);
                return VK_NULL_HANDLE;
            }

            if (!moduleCache)
            {
                modulesToDestroy.push_back(module);
            }
            stages.push_back(VkPipelineShaderStageCreateInfo{
                .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                .pNext = nullptr,
                .flags = 0,
                .stage = stageDesc.stage,
                .module = module,
                .pName = entryName,
                .pSpecializationInfo = specInfo
            });
        }


        if (stages.empty())
        {
            LOG_ERROR("VulkanPipelineCache", "No shader stages provided for graphics pipeline: {}", desc.debugName);
            return VK_NULL_HANDLE;
        }

        if (hasMeshShader && !context.GetCapabilities().meshShaders)
        {
            DestroyModules();
            LOG_ERROR("VulkanPipelineCache", "Mesh/Task shaders are not supported on this device: {}", desc.debugName);
            return VK_NULL_HANDLE;
        }

        VkPipelineRenderingCreateInfo renderingInfo{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
            .pNext = nullptr,
            .viewMask = 0,
            .colorAttachmentCount = static_cast<uint32_t>(desc.colorAttachmentFormats.size()),
            .pColorAttachmentFormats = desc.colorAttachmentFormats.empty()
                                           ? nullptr
                                           : desc.colorAttachmentFormats.data(),
            .depthAttachmentFormat = desc.depthAttachmentFormat,
            .stencilAttachmentFormat = VK_FORMAT_UNDEFINED
        };

        const std::array<VkDynamicState, 2> dynamicStates = {
            VK_DYNAMIC_STATE_VIEWPORT,
            VK_DYNAMIC_STATE_SCISSOR
        };

        VkPipelineDynamicStateCreateInfo dynamicState{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .dynamicStateCount = static_cast<uint32_t>(dynamicStates.size()),
            .pDynamicStates = dynamicStates.data()
        };

        VkPipelineViewportStateCreateInfo viewportState{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .viewportCount = 1,
            .pViewports = nullptr,
            .scissorCount = 1,
            .pScissors = nullptr
        };

        VkPipelineVertexInputStateCreateInfo vertexInputInfo{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .vertexBindingDescriptionCount = static_cast<uint32_t>(desc.vertexBindings.size()),
            .pVertexBindingDescriptions = desc.vertexBindings.empty() ? nullptr : desc.vertexBindings.data(),
            .vertexAttributeDescriptionCount = static_cast<uint32_t>(desc.vertexAttributes.size()),
            .pVertexAttributeDescriptions = desc.vertexAttributes.empty() ? nullptr : desc.vertexAttributes.data()
        };

        VkPipelineInputAssemblyStateCreateInfo inputAssembly{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .topology = static_cast<VkPrimitiveTopology>(desc.primitiveTopology),
            .primitiveRestartEnable = VK_FALSE
        };

        VkPipelineRasterizationStateCreateInfo rasterizer{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .depthClampEnable = desc.depthClampEnable ? VK_TRUE : VK_FALSE,
            .rasterizerDiscardEnable = VK_FALSE,
            .polygonMode = static_cast<VkPolygonMode>(desc.polygonMode),
            .cullMode = static_cast<VkCullModeFlags>(desc.cullMode),
            .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
            .depthBiasEnable = VK_FALSE,
            .depthBiasConstantFactor = 0.0f,
            .depthBiasClamp = 0.0f,
            .depthBiasSlopeFactor = 0.0f,
            .lineWidth = 1.0f
        };

        VkPipelineMultisampleStateCreateInfo multisampling{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
            .sampleShadingEnable = VK_FALSE,
            .minSampleShading = 1.0f,
            .pSampleMask = nullptr,
            .alphaToCoverageEnable = VK_FALSE,
            .alphaToOneEnable = VK_FALSE
        };

        VkPipelineDepthStencilStateCreateInfo depthStencil{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .depthTestEnable = desc.depthTest ? VK_TRUE : VK_FALSE,
            .depthWriteEnable = desc.depthWrite ? VK_TRUE : VK_FALSE,
            .depthCompareOp = static_cast<VkCompareOp>(desc.depthCompareOp),
            .depthBoundsTestEnable = VK_FALSE,
            .stencilTestEnable = VK_FALSE,
            .front = {},
            .back = {},
            .minDepthBounds = 0.0f,
            .maxDepthBounds = 1.0f
        };

        std::vector<VkPipelineColorBlendAttachmentState> blendAttachments(desc.colorAttachmentFormats.size());
        for (size_t i = 0; i < desc.colorAttachmentFormats.size(); ++i)
        {
            auto& blend = blendAttachments[i];
            blend.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

            switch (desc.blendMode)
            {
            case BlendMode::Opaque:
                blend.blendEnable = VK_FALSE;
                break;
            case BlendMode::AlphaBlend:
                blend.blendEnable = VK_TRUE;
                blend.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
                blend.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
                blend.colorBlendOp = VK_BLEND_OP_ADD;
                blend.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
                blend.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
                blend.alphaBlendOp = VK_BLEND_OP_ADD;
                break;
            case BlendMode::Additive:
                blend.blendEnable = VK_TRUE;
                blend.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
                blend.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
                blend.colorBlendOp = VK_BLEND_OP_ADD;
                blend.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
                blend.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
                blend.alphaBlendOp = VK_BLEND_OP_ADD;
                break;
            }
        }

        VkPipelineColorBlendStateCreateInfo colorBlending{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .logicOpEnable = VK_FALSE,
            .logicOp = VK_LOGIC_OP_COPY,
            .attachmentCount = static_cast<uint32_t>(blendAttachments.size()),
            .pAttachments = blendAttachments.empty() ? nullptr : blendAttachments.data(),
            .blendConstants = {0.0f, 0.0f, 0.0f, 0.0f}
        };

        VkGraphicsPipelineCreateInfo pipelineInfo{
            .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
            .pNext = &renderingInfo,
            .flags = 0,
            .stageCount = static_cast<uint32_t>(stages.size()),
            .pStages = stages.data(),
            .pVertexInputState = hasMeshShader ? nullptr : &vertexInputInfo,
            .pInputAssemblyState = hasMeshShader ? nullptr : &inputAssembly,
            .pTessellationState = nullptr,
            .pViewportState = &viewportState,
            .pRasterizationState = &rasterizer,
            .pMultisampleState = &multisampling,
            .pDepthStencilState = &depthStencil,
            .pColorBlendState = &colorBlending,
            .pDynamicState = &dynamicState,
            .layout = pipelineLayout,
            .renderPass = VK_NULL_HANDLE,
            .subpass = 0,
            .basePipelineHandle = VK_NULL_HANDLE,
            .basePipelineIndex = -1
        };

        VkPipeline pipeline = VK_NULL_HANDLE;
        VkResult res = vkCreateGraphicsPipelines(context.Device(), nullptr, 1, &pipelineInfo, nullptr, &pipeline);

        DestroyModules();

        if (res != VK_SUCCESS || pipeline == VK_NULL_HANDLE)
        {
            LOG_ERROR("VulkanPipelineCache", "vkCreateGraphicsPipelines failed for: {}", desc.debugName);
            return VK_NULL_HANDLE;
        }

        if (!desc.debugName.empty())
        {
            context.SetObjectName(pipeline, desc.debugName);
        }

        return pipeline;
    }

    VkPipeline PipelineCache::BuildComputePipeline(const ComputePipelineDesc& desc,
                                                   VkPipelineLayout pipelineLayout,
                                                   ShaderModuleCache* moduleCache)
    {

        const char* entryName = desc.entryPoint.empty() ? "main" : desc.entryPoint.c_str();
        VkShaderModule compModule = CreateShaderModule(desc.computeShaderPath, VK_SHADER_STAGE_COMPUTE_BIT, entryName, moduleCache);

        if (compModule == VK_NULL_HANDLE)
        {
            LOG_ERROR("VulkanPipelineCache", "Failed to load compute shader for: {}", desc.debugName);
            return VK_NULL_HANDLE;
        }


        PackedSpecialization packedSpec;
        VkPipelineShaderStageCreateInfo stageInfo{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .stage = VK_SHADER_STAGE_COMPUTE_BIT,
            .module = compModule,
            .pName = desc.entryPoint.empty() ? "main" : desc.entryPoint.c_str(),
            .pSpecializationInfo = packedSpec.Pack(desc.specializationConstants)
        };

        VkComputePipelineCreateInfo computePipelineInfo{
            .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .stage = stageInfo,
            .layout = pipelineLayout,
            .basePipelineHandle = VK_NULL_HANDLE,
            .basePipelineIndex = -1
        };

        VkPipeline pipeline = VK_NULL_HANDLE;
        VkResult res = vkCreateComputePipelines(context.Device(), nullptr, 1, &computePipelineInfo, nullptr, &pipeline);

        if (!moduleCache)
        {
            vkDestroyShaderModule(context.Device(), compModule, nullptr);
        }

        if (res != VK_SUCCESS || pipeline == VK_NULL_HANDLE)
        {
            LOG_ERROR("VulkanPipelineCache", "vkCreateComputePipelines failed for: {}", desc.debugName);
            return VK_NULL_HANDLE;
        }

        if (!desc.debugName.empty())
        {
            context.SetObjectName(pipeline, desc.debugName);
        }

        return pipeline;
    }

    void PipelineCache::ReloadAllShaders()
    {
        vkDeviceWaitIdle(context.Device());
        std::lock_guard<std::mutex> lock(cacheMutex);

        shadersStats = {};
        ShaderModuleCache moduleCache;

        size_t reloaded = 0;
        size_t failed = 0;

        for (const auto& [hash, desc] : graphicsDescs)
        {
            auto psoIt = pipelineMap.find(hash);
            if (psoIt == pipelineMap.end() || !psoIt->second)
            {
                continue;
            }

            VkPipeline newPipeline = BuildGraphicsPipeline(desc, psoIt->second->GetLayout(), &moduleCache);
            if (newPipeline != VK_NULL_HANDLE)
            {
                psoIt->second->ReplacePipeline(newPipeline);
                ++reloaded;
            }
            else
            {
                LOG_WARN("VulkanPipelineCache", "Keeping existing graphics pipeline for: {}", desc.debugName);
                ++failed;
            }
        }

        for (const auto& [hash, desc] : computeDescs)
        {
            auto psoIt = pipelineMap.find(hash);
            if (psoIt == pipelineMap.end() || !psoIt->second)
            {
                continue;
            }

            VkPipeline newPipeline = BuildComputePipeline(desc, psoIt->second->GetLayout(), &moduleCache);
            if (newPipeline != VK_NULL_HANDLE)
            {
                psoIt->second->ReplacePipeline(newPipeline);
                ++reloaded;
            }
            else
            {
                LOG_WARN("VulkanPipelineCache", "Keeping existing compute pipeline for: {}", desc.debugName);
                ++failed;
            }
        }

        for (auto& [key, module] : moduleCache)
        {
            if (module != VK_NULL_HANDLE)
            {
                vkDestroyShaderModule(context.Device(), module, nullptr);
            }
        }

        shadersStats.reloadedCount = static_cast<uint32_t>(reloaded);
        shadersStats.failedCount = static_cast<uint32_t>(failed);

        LOG_INFO("VulkanPipelineCache", "Reloaded {} pipelines ({} failed).", reloaded, failed);
    }

    uint64_t PipelineCache::HashGraphicsDesc(const GraphicsPipelineDesc& desc) const
    {
        uint64_t hash = 1ull;
        HashCombine(hash, reinterpret_cast<uintptr_t>(bindlessLayout));
        HashCombine(hash, desc.shaderStages.size());
        for (const auto& stage : desc.shaderStages)
        {
            HashCombine(hash, static_cast<uint32_t>(stage.stage));
            HashCombine(hash, Hash64(stage.path));
            HashCombine(hash, Hash64(stage.entryPoint));
        }
        HashCombine(hash, desc.vertexBindings.size());
        for (const auto& b : desc.vertexBindings)
        {
            HashCombine(hash, b.binding, b.stride, static_cast<uint32_t>(b.inputRate));
        }
        HashCombine(hash, desc.vertexAttributes.size());
        for (const auto& a : desc.vertexAttributes)
        {
            HashCombine(hash, a.location, a.binding, static_cast<uint32_t>(a.format), a.offset);
        }
        HashCombine(hash, static_cast<uint32_t>(desc.cullMode));
        HashCombine(hash, static_cast<uint32_t>(desc.polygonMode), static_cast<uint32_t>(desc.primitiveTopology));
        HashCombine(hash, desc.depthTest);
        HashCombine(hash, desc.depthWrite);
        HashCombine(hash, static_cast<uint32_t>(desc.depthCompareOp));
        HashCombine(hash, static_cast<uint32_t>(desc.blendMode));
        HashCombine(hash, desc.colorAttachmentFormats.size());
        for (VkFormat format : desc.colorAttachmentFormats)
        {
            HashCombine(hash, static_cast<uint32_t>(format));
        }
        HashCombine(hash, desc.specializationConstants.size());
        for (const auto& sc : desc.specializationConstants)
        {
            HashCombine(hash, sc.id, sc.size, sc.rawValue);
        }
        HashCombine(hash, desc.descriptorSetLayouts.size());
        for (VkDescriptorSetLayout setLayout : desc.descriptorSetLayouts)
        {
            HashCombine(hash, reinterpret_cast<uintptr_t>(setLayout));
        }
        HashCombine(hash, static_cast<uint32_t>(desc.depthAttachmentFormat));
        HashCombine(hash, desc.depthClampEnable);
        HashCombine(hash, desc.pushConstantSize);
        return hash;
    }

    uint64_t PipelineCache::HashComputeDesc(const ComputePipelineDesc& desc) const
    {
        uint64_t hash = 2ull;
        HashCombine(hash, reinterpret_cast<uintptr_t>(bindlessLayout));
        HashCombine(hash, Hash64(desc.computeShaderPath));
        HashCombine(hash, Hash64(desc.entryPoint));
        HashCombine(hash, desc.specializationConstants.size());
        for (const auto& sc : desc.specializationConstants)
        {
            HashCombine(hash, sc.id, sc.size, sc.rawValue);
        }
        HashCombine(hash, desc.descriptorSetLayouts.size());
        for (VkDescriptorSetLayout setLayout : desc.descriptorSetLayouts)
        {
            HashCombine(hash, reinterpret_cast<uintptr_t>(setLayout));
        }
        HashCombine(hash, desc.pushConstantSize);
        return hash;
    }


    VkShaderModule PipelineCache::CreateShaderModule(const std::string& path,
                                                     VkShaderStageFlagBits stage,
                                                     std::string_view entryPoint,
                                                     ShaderModuleCache* moduleCache)
    {
        const bool isSpirv = IsSpirvPath(path);
        const std::filesystem::path resolved = isSpirv ? std::filesystem::path(path) : ResolveSourceShaderPath(path);
        const std::string normalizedKey = resolved.lexically_normal().generic_string();
        ShaderModuleKey cacheKey{normalizedKey, stage, std::string(entryPoint)};

        if (moduleCache)
        {
            auto it = moduleCache->find(cacheKey);
            if (it != moduleCache->end())
            {
                return it->second;
            }
        }

        auto cacheResult = [&](VkShaderModule mod) -> VkShaderModule
        {
            if (moduleCache)
            {
                (*moduleCache)[cacheKey] = mod;
            }
            return mod;
        };

        const void* codePtr = nullptr;
        size_t codeSize = 0;

        // Keep backing storage alive until vkCreateShaderModule returns
        std::vector<char> spvBytes;
        ShaderCompilationResult compileResult;

        if (isSpirv)
        {
            spvBytes = ReadShaderFile(path);
            codePtr = spvBytes.data();
            codeSize = spvBytes.size();
        }
        else {
            compileResult = ShaderCompiler::CompileShader(
                resolved,
                entryPoint,
                ToShaderStage(stage),
                optimizeShaders
            );

            ShaderReloadEntry& entry = shadersStats.shaders[normalizedKey];
            if (entry.path.empty())
            {
                entry.path = path;
            }
            entry.stages |= stage;
            entry.compileMs += compileResult.compileMs;
            uint32_t warnings = 0;
            uint32_t errors = 0;
            CountDiagnostics(compileResult.errorMessage, warnings, errors);
            if (!compileResult.success && errors == 0)
            {
                errors = 1;
            }
            entry.warningCount += warnings;
            entry.errorCount += errors;
            if (!compileResult.errorMessage.empty())
            {
                if (!entry.diagnostics.empty())
                {
                    entry.diagnostics += '\n';
                }
                entry.diagnostics += compileResult.errorMessage;
            }
            entry.succeeded = entry.succeeded && compileResult.success;

            if (!compileResult.success || !compileResult.spirvBytecode)
            {
                LOG_ERROR("VulkanPipelineCache", "Failed to compile shader '{}' ({}):\n{}",
                          resolved.string(), entryPoint, compileResult.errorMessage);
                return cacheResult(VK_NULL_HANDLE);
            }

            if (!compileResult.errorMessage.empty())
            {
                LOG_WARN("VulkanPipelineCache", "Shader warnings for '{}':\n{}",
                         resolved.string(), compileResult.errorMessage);
            }

            codePtr = compileResult.spirvBytecode->getBufferPointer();
            codeSize = compileResult.spirvBytecode->getBufferSize();
        }

        if (!codePtr || codeSize == 0 || (codeSize % 4) != 0)
        {
            if (!isSpirv)
            {
                shadersStats.shaders[normalizedKey].succeeded = false;
            }
            LOG_ERROR("VulkanPipelineCache", "Invalid shader bytecode (empty or not multiple of 4): {}", path);
            return cacheResult(VK_NULL_HANDLE);
        }

        VkShaderModuleCreateInfo createInfo{
            .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .codeSize = codeSize,
            .pCode = reinterpret_cast<const uint32_t*>(codePtr)
        };

        VkShaderModule shaderModule = VK_NULL_HANDLE;
        VkResult res = vkCreateShaderModule(context.Device(), &createInfo, nullptr, &shaderModule);
        if (res != VK_SUCCESS)
        {
            if (!isSpirv)
            {
                shadersStats.shaders[normalizedKey].succeeded = false;
            }
            LOG_ERROR("VulkanPipelineCache", "vkCreateShaderModule failed for: {}", path);
            return cacheResult(VK_NULL_HANDLE);
        }

        return cacheResult(shaderModule);
    }


    std::vector<char> PipelineCache::ReadShaderFile(const std::string& path)
    {
        std::filesystem::path p(path);
        std::string filename = p.filename().string();
        std::string spvFilename = filename.ends_with(".spv") ? filename : (filename + ".spv");
        std::string spvPath = path.ends_with(".spv") ? path : (path + ".spv");

        const std::vector<std::string> candidates = {
            spvPath,
            std::string(VKVW_SHADER_DIR) + "/" + spvFilename,
            "shaders/" + spvFilename,
        };

        std::ifstream file;
        for (const auto& cand : candidates)
        {
            file.open(cand, std::ios::ate | std::ios::binary);
            if (file.is_open())
            {
                break;
            }
            file.clear();
        }

        if (!file.is_open())
        {
            LOG_ERROR("VulkanPipelineCache", "Failed to open shader file: {}", path);
            return {};
        }

        const size_t fileSize = static_cast<size_t>(file.tellg());
        std::vector<char> buffer(fileSize);
        file.seekg(0);
        file.read(buffer.data(), static_cast<std::streamsize>(fileSize));
        file.close();
        return buffer;
    }
}