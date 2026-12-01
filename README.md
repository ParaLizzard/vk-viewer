# vk-viewer
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C.svg)
![Vulkan](https://img.shields.io/badge/Vulkan-1.3%2B-AC162C.svg)

A lightweight C++20 Vulkan 1.3 sandbox library built to host real-time and neural rendering technique demos.
Handles windowing, device bootstrapping, VMA memory allocation, and Dear ImGui profiling overlays without heavyweight engine overhead.

## Features & Status
This project is heavily in early stages and should not be used yet!

- [x] GLFW window abstraction and KHR surface management (`vkvw::Window`)
- [ ] Vulkan 1.3 instance, discrete GPU selection, and queue setup (`vkvw::Context`)
- [ ] Swapchain management with dynamic rendering and Synchronization2
- [ ] VMA `Buffer` and `Image` wrappers (including `VK_KHR_16bit_storage` SSBO support)
- [ ] Dear ImGui overlay with `VkQueryPool` GPU frame-time profiling

## Integration (CMake `FetchContent`)
```cmake
include(FetchContent)
FetchContent_Declare(
    vk-viewer
    GIT_REPOSITORY [https://github.com/paralizzard/vk-viewer.git](https://github.com/paralizzard/vk-viewer.git)
    GIT_TAG        v0.1.0
)
FetchContent_MakeAvailable(vulkan_ml_viewer)

target_link_libraries(your_app PRIVATE VulkanMLViewer::Viewer)
```

## Build Locally
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

## License
Licensed under the MIT license

