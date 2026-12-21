# vk-viewer
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C.svg)
![Vulkan](https://img.shields.io/badge/Vulkan-1.3%2B-AC162C.svg)

A lightweight **C++20 / Vulkan 1.3** rendering sandbox library built to host real-time graphics and neural rendering demos without heavyweight engine overhead.

Every time you want to test a new ambient occlusion technique, neural compression, or rendering paper, you usually spend more time writing Vulkan boilerplate than the technique itself. `vk-viewer` solves that: include it via CMake, write a small config and your render passes, and keep your repository strictly focused on the technique itself. Clean for portfolios, experiments, and sharing with others.

> **Status:** Active development (pre v0.1.0). Core RHI, windowing, input/events, and pass host are in place but as well as APIs may evolve.

## Why vk-viewer?
- **Minimal repo footprint** — Pull it in with CMake `FetchContent` so your demo repository only contains the files that actually matter.
- **Fast prototyping** — Skip device setup, swapchain management, and memory boilerplate to get straight to writing passes and shaders.
- **Built for iteration** — Reload shaders and via dynamic passes, even render passes at runtime without restarting the viewer.
- **Technique-agnostic** — Designed for real-time graphics and neural rendering of any type.

## Features
- **Zero-boilerplate Vulkan 1.3 setup** — Automatic GPU selection, validation layer setup, swapchain management, and memory allocation out of the box.
- **Bindless resource workflow** — Unified descriptor management with immutable samplers, dynamic texture/storage arrays, acceleration structure support, and safe frame-delayed slot recycling.
- **Modern command & memory pipeline** — Dynamic Rendering, Synchronization2 barriers, Buffer Device Address (BDA) support, indirect/count draws, and per-frame transient upload arenas with deferred deletion.
- **Pipeline caching & shader iteration** — Hashed graphics/compute pipeline caching with specialization constants, Shader-to-SPIR-V compilation (vertex, fragment, compute, task, and mesh stages), and live shader reload.
- **Plugin-ready pass architecture** — Plug in self-contained render passes without modifying core host code.
- **Built-in debugging & diagnostics** — Debug object naming, command buffer labels, structured `std::format` logging with source locations, and assertion/verification macros.
- **Input & event handling** — GLFW windowing, context-stacked action/axis input mapping, and synchronous or thread-safe queued event dispatch.

## Prerequisites
- **CMake** 4.0+
- **C++20** compiler (MSVC, Clang, or MinGW-w64)
- **Vulkan SDK** 1.3+ (including `slangc` and `VMA`)
- **GLFW** 3.4 *(fetched automatically via CMake `FetchContent` if not found locally)*

## Integration (CMake `FetchContent`)
```cmake
include(FetchContent)

FetchContent_Declare(
    vk-viewer
    GIT_REPOSITORY [https://github.com/paralizzard/vk-viewer.git](https://github.com/paralizzard/vk-viewer.git)
    GIT_TAG        v0.1.0
)
FetchContent_MakeAvailable(vk-viewer)

target_link_libraries(your_app PRIVATE vkvw::vkvw)
```

## Minimal Usage
```cpp
#include "vkvw/core/Viewer.h"

int main()
{
    vkvw::ViewerConfig config{};
    config.width = 1280;
    config.height = 720;
    config.title = "vk-viewer demo";
    config.enableValidation = true;

    vkvw::Viewer viewer{config};
    // viewer.AddRenderPass(std::make_unique<YourRenderPass>());
    viewer.Run();

    return 0;
}
```

## Build Locally
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

## Roadmap
- Plugin hot-reloading (`IPlugin` / `PluginReloadEvent`)
- Dear ImGui overlay and GPU frame-time profiling (`VkQueryPool`)
- Expanded demo passes and example shaders

## License
Licensed under the [MIT License](LICENSE) — Copyright (c) 2026 Martin Varga and contributors.

