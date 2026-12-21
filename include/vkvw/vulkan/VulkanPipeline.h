// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// VulkanPipeline.h
// Vulkan Pipeline abstraction

#pragma once
#include <cstring>
#include <string>
#include <vulkan/vulkan.h>

#include "Context.h"
#include <vector>
#include "vkvw/core/CoreDefines.h"

namespace vkvw
{
    // Pipeline parameters
    enum class CullMode
    {
        None = VK_CULL_MODE_NONE,
        Back = VK_CULL_MODE_BACK_BIT,
        Front = VK_CULL_MODE_FRONT_BIT
    };

    enum class CompareOp
    {
        Less = VK_COMPARE_OP_LESS,
        LessOrEqual = VK_COMPARE_OP_LESS_OR_EQUAL,
        Greater = VK_COMPARE_OP_GREATER,
        Always = VK_COMPARE_OP_ALWAYS
    };

    enum class BlendMode
    {
        Opaque,
        AlphaBlend,
        Additive
    };

    enum class PolygonMode
    {
        Fill = VK_POLYGON_MODE_FILL,
        Line = VK_POLYGON_MODE_LINE,
        Point = VK_POLYGON_MODE_POINT
    };

    enum class PrimitiveTopology
    {
        TriangleList = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
        TriangleFan = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_FAN,
        TriangleStrip = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP,
        LineList = VK_PRIMITIVE_TOPOLOGY_LINE_LIST,
        LineStrip = VK_PRIMITIVE_TOPOLOGY_LINE_STRIP,
        PointList = VK_PRIMITIVE_TOPOLOGY_POINT_LIST
    };

    /**
     * @brief Describes a single shader stage
     */
    struct ShaderStageDesc
    {
        VkShaderStageFlagBits stage = VK_SHADER_STAGE_VERTEX_BIT;
        std::string path;
        std::string entryPoint = "main";
    };

    /**
     * @brief Describes a single shader stage
     */
    struct SpecializationConstant
    {
        uint32_t id = 0;
        uint64_t rawValue = 0;
        uint32_t size = sizeof(uint32_t);

        SpecializationConstant() = default;

        // bool is only 1 byte thus 4 byte VkBool32 is needed
        constexpr SpecializationConstant(uint32_t id, bool val) noexcept
            : id(id), rawValue(val ? VK_TRUE : VK_FALSE), size(sizeof(VkBool32))
        {
        }

        // Ensures that the type is trivial(no constructor), not bool and smaller than 64bit (so it fits in rawValue)
        template <typename T>
            requires (std::is_trivially_copyable_v<T> && !std::is_same_v<T, bool> && sizeof(T) <= sizeof(uint64_t))
        SpecializationConstant(uint32_t id, const T& val) noexcept
            : id(id), size(sizeof(T))
        {
            std::memcpy(&rawValue, &val, sizeof(T));
        }
    };

    /**
     * @brief Describes a full Graphics pipeline for its creation
     */
    struct GraphicsPipelineDesc
    {
        std::string debugName;
        std::vector<ShaderStageDesc> shaderStages;
        std::vector<SpecializationConstant> specializationConstants;
        std::vector<VkVertexInputBindingDescription> vertexBindings;
        std::vector<VkVertexInputAttributeDescription> vertexAttributes;
        std::vector<VkDescriptorSetLayout> descriptorSetLayouts;

        CullMode cullMode = CullMode::Back;
        bool depthTest = true;
        bool depthWrite = true;
        bool depthClampEnable = false;
        CompareOp depthCompareOp = CompareOp::LessOrEqual;
        BlendMode blendMode = BlendMode::Opaque;
        PolygonMode polygonMode = PolygonMode::Fill;
        PrimitiveTopology primitiveTopology = PrimitiveTopology::TriangleList;
        std::vector<VkFormat> colorAttachmentFormats;
        VkFormat depthAttachmentFormat = VK_FORMAT_UNDEFINED;
        uint32_t pushConstantSize = 128;
    };

    /**
     * @brief Describes a full Compute pipeline for its creation
     */
    struct ComputePipelineDesc
    {
        std::string debugName;
        std::string computeShaderPath;
        std::vector<SpecializationConstant> specializationConstants;
        std::vector<VkDescriptorSetLayout> descriptorSetLayouts;

        std::string entryPoint = "main";
        uint32_t pushConstantSize = 128;
    };

    class PipelineCache;

    class Pipeline
    {
    public:
        Pipeline(Context& context,
                 VkPipeline pipeline,
                 VkPipelineLayout layout,
                 VkPipelineBindPoint bindPoint);
        ~Pipeline();

        // Non copyable but movable
        ENGINE_NON_COPYABLE(Pipeline);
        Pipeline(Pipeline&& other) noexcept;
        Pipeline& operator=(Pipeline&& other) noexcept;

        ENGINE_NODISCARD VkPipeline GetPipeline() const noexcept { return pipeline; }
        ENGINE_NODISCARD VkPipelineLayout GetLayout() const noexcept { return layout; }
        ENGINE_NODISCARD VkPipelineBindPoint GetBindPoint() const noexcept { return bindPoint; }

    private:
        friend class PipelineCache;
        void ReplacePipeline(VkPipeline newPipeline);

        Context& context;
        VkPipeline pipeline = VK_NULL_HANDLE;
        VkPipelineLayout layout = VK_NULL_HANDLE;
        VkPipelineBindPoint bindPoint{};
    };
}