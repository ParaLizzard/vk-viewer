// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// ShaderCompiler.cpp

#include "vkvw/shader/ShaderCompiler.h"

#include <array>
#include <fstream>
#include <sstream>
#include <string>

#include "vkvw/core/Assert.h"
#include "vkvw/core/Hash.h"
#include "vkvw/core/Log.h"

namespace vkvw
{
    static Slang::ComPtr<slang::IGlobalSession> globalSession;

    static std::string getDiagnosticsString(slang::IBlob* diag)
    {
        if (diag && diag->getBufferSize() > 0) {
            return std::string(static_cast<const char*>(diag->getBufferPointer()),
                               diag->getBufferSize());
        }
        return {};
    }

    void ShaderCompiler::Initialize()
    {
        SlangGlobalSessionDesc desc{};
        desc.apiVersion = SLANG_API_VERSION;
        desc.enableGLSL = true;
        desc.minLanguageVersion = SLANG_LANGUAGE_VERSION_2026;
        desc.structureSize = sizeof(SlangGlobalSessionDesc);

        SlangResult res = slang::createGlobalSession(&desc, globalSession.writeRef());
        ENGINE_VERIFY(res == SLANG_OK, "Couldnt initialize shader compiler");
    }

    void ShaderCompiler::Shutdown()
    {
        globalSession = nullptr;
    }


    ShaderCompilationResult ShaderCompiler::CompileShader(std::string_view sourceCode,
                                                          std::string_view filename,
                                                          std::string_view entryPointName,
                                                          ShaderStage stage,
                                                          bool optimize)
    {
        ENGINE_VERIFY(globalSession != nullptr, "Shader compiler was not initialized");

        const auto start = std::chrono::steady_clock::now();
        ShaderCompilationResult shaderResult;

        // Set shader target description
        std::array<slang::TargetDesc, 1> targets = { {
            {
                .format = SLANG_SPIRV,
                .profile = globalSession->findProfile("spirv_1_6"),
            }
        } };

        // Compiler options
        std::array<slang::CompilerOptionEntry, 3> options{};
        options[0].name = slang::CompilerOptionName::Optimization;
        options[0].value.kind = slang::CompilerOptionValueKind::Int;
        options[0].value.intValue0 = optimize ? SLANG_OPTIMIZATION_LEVEL_DEFAULT : SLANG_OPTIMIZATION_LEVEL_NONE;

        options[1].name = slang::CompilerOptionName::EmitSpirvDirectly;
        options[1].value.kind = slang::CompilerOptionValueKind::Int;
        options[1].value.intValue0 = 1;

        options[2].name = slang::CompilerOptionName::VulkanUseEntryPointName;
        options[2].value.kind = slang::CompilerOptionValueKind::Int;
        options[2].value.intValue0 = 1;

        std::array<const char*, 1> searchPaths = {
            #ifdef VKVW_SHADER_SOURCE_DIR
                VKVW_SHADER_SOURCE_DIR
            #else
                "shaders"
            #endif
        };

        // Describe the session
        slang::SessionDesc sessionDesc = {};
        sessionDesc.targets = targets.data();
        sessionDesc.targetCount = static_cast<SlangInt>(targets.size());
        sessionDesc.searchPaths = searchPaths.data();
        sessionDesc.searchPathCount = static_cast<SlangInt>(searchPaths.size());
        sessionDesc.compilerOptionEntries = options.data();
        sessionDesc.compilerOptionEntryCount = static_cast<uint32_t>(options.size());

        Slang::ComPtr<slang::ISession> session;
        SlangResult res = globalSession->createSession(sessionDesc, session.writeRef());
        if (SLANG_FAILED(res) || !session) {
            shaderResult.errorMessage = "Failed to create Slang session";
            return shaderResult;
        }

        std::string moduleName(filename);
        std::string pathStr(filename);
        std::string sourceStr(sourceCode);

        Slang::ComPtr<slang::IBlob> diag;

        // Load module
        Slang::ComPtr<slang::IModule> module(
            session->loadModuleFromSourceString(
                moduleName.c_str(),
                pathStr.c_str(),
                sourceStr.c_str(),
                diag.writeRef()
                )
            );

        shaderResult.errorMessage += getDiagnosticsString(diag);
        if (!module) {
            return shaderResult;
        }

        std::string entryPointStr(entryPointName);

        // Check entrypoint
        Slang::ComPtr<slang::IEntryPoint> entryPoint;
        diag = nullptr;
        res = module->findAndCheckEntryPoint(entryPointStr.c_str(), static_cast<SlangStage>(stage),
                                     entryPoint.writeRef(), diag.writeRef());
        shaderResult.errorMessage += getDiagnosticsString(diag);
        if (SLANG_FAILED(res) || !entryPoint) {
            if (shaderResult.errorMessage.empty()) {
                shaderResult.errorMessage = "Entry point not found: " + entryPointStr;
            }
            return shaderResult;
        }

        std::array<slang::IComponentType*, 2> components = { module.get(), entryPoint.get() };
        Slang::ComPtr<slang::IComponentType> composed;
        diag = nullptr;
        res = session->createCompositeComponentType(
            components.data(), components.size(), composed.writeRef(), diag.writeRef());
        shaderResult.errorMessage += getDiagnosticsString(diag);
        if (SLANG_FAILED(res) || !composed) {
            return shaderResult;
        }

        Slang::ComPtr<slang::IComponentType> linked;
        diag = nullptr;
        res = composed->link(linked.writeRef(), diag.writeRef());
        shaderResult.errorMessage += getDiagnosticsString(diag);
        if (SLANG_FAILED(res) || !linked) {
            return shaderResult;
        }

        diag = nullptr;
        // Get target SPIR-V code
        res = linked->getTargetCode(0, shaderResult.spirvBytecode.writeRef(), diag.writeRef());
        shaderResult.errorMessage += getDiagnosticsString(diag);
        if (SLANG_FAILED(res) || !shaderResult.spirvBytecode) {
            return shaderResult;
        }

        auto elapsedMs = [&]() {
            return std::chrono::duration<float, std::milli>(
                std::chrono::steady_clock::now() - start).count();
        };

        shaderResult.compileMs = elapsedMs();
        shaderResult.success = true;
        return shaderResult;
    }

    ShaderCompilationResult ShaderCompiler::CompileShader(const std::filesystem::path& path,
                                                          std::string_view entryPoint,
                                                          ShaderStage stage,
                                                          bool optimize)
    {
        std::ifstream file(path, std::ios::in | std::ios::binary);
        if (!file.is_open()) {
            ShaderCompilationResult res;
            res.errorMessage = "Failed to open shader file: " + path.string();
            return res;
        }

        // Read file
        std::ostringstream ss;
        ss << file.rdbuf();

        return CompileShader(ss.str(), path.string(), entryPoint, stage, optimize);
    }

    uint64_t ShaderCompiler::ComputeShaderHash(const std::filesystem::path& path)
    {
        std::ifstream file(path, std::ios::in | std::ios::binary);
        if (!file.is_open()) {
            return 0;
        }

        std::ostringstream ss;
        ss << file.rdbuf();
        std::string content = ss.str();
        return Hash64(content);
    }
}
