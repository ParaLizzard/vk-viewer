// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// ShaderCompiler.h
// Shader compiler that takes source code and turns it into SPIR-V at runtime

#pragma once
#include <cstdint>
#include <filesystem>
#include <slang/slang-com-ptr.h>
#include <slang/slang.h>
#include <vector>

namespace vkvw
{
    /**
     *  @brief Maps shader stages to Slangc stages
     */
    enum class ShaderStage : uint8_t
    {
        Vertex = SLANG_STAGE_VERTEX,
        Fragment = SLANG_STAGE_FRAGMENT,
        Compute = SLANG_STAGE_COMPUTE,
        Task = SLANG_STAGE_AMPLIFICATION,
        Mesh = SLANG_STAGE_MESH,
    };

    struct ShaderCompilationResult
    {
        Slang::ComPtr<slang::IBlob> spirvBytecode;
        float compileMs = 0;
        std::string errorMessage;
        bool success = false;
    };

    class ShaderCompiler
    {
    public:
        static void Initialize();
        static void Shutdown();

        static ShaderCompilationResult CompileShader(std::string_view sourceCode, std::string_view filename,
                                                     std::string_view entryPoint, ShaderStage stage,
                                                     bool optimize = true);

        /**
         *  @brief Compiles a single shader source file to SPIR-V shader
         *
         *  @param path Path to shader source
         *  @param entryPoint Name of the shader function to use as entryPoint
         *  @param stage Specifies which shader stage is used
         *  @param optimize If shader should be optimized
         *  @return Shader compile result and diagnostic
         */
        static ShaderCompilationResult CompileShader(const std::filesystem::path& path, std::string_view entryPoint,
                                                     ShaderStage stage, bool optimize = true);

        static uint64_t ComputeShaderHash(const std::filesystem::path& path);
    };
} // namespace vkvw
