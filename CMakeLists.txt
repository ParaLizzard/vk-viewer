# Licensed under MIT License
# Copyright (c) 2026 Martin Varga
#
# CMakeLists.txt
# Main CMake script

cmake_minimum_required(VERSION 4.00)
project(vk_viewer VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
#set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

find_package(Vulkan REQUIRED)

# Locate slangc inside the installed Vulkan SDK
find_program(SLANGC_EXECUTABLE slangc
        HINTS "${Vulkan_INCLUDE_DIRS}/../bin"
)

# Disable unneeded glfw extras
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

# Fetch git glfw if not available
FetchContent_Declare(
        glfw
        GIT_REPOSITORY https://github.com/glfw/glfw.git
        GIT_TAG        3.4
        GIT_SHALLOW    TRUE
        FIND_PACKAGE_ARGS NAMES glfw3
)
FetchContent_MakeAvailable(glfw)

add_library(vkvw STATIC
        src/Context.cpp
        include/vkvw/Context.h
        include/vkvw/Window.h
        src/Window.cpp
        include/vkvw/VulkanImage.h
        include/vkvw/VulkanUtils.h
        include/vkvw/VulkanBuffer.h
        src/VulkanImage.cpp
        src/VulkanBuffer.cpp
        include/vkvw/Assert.h
        include/vkvw/Log.h
        src/Log.cpp
        src/VulkanUtils.cpp
        include/vkvw/LinearBufferArena.h
)
add_library(vkvw::vkvw ALIAS vkvw)

target_include_directories(vkvw
        PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

target_link_libraries(vkvw
        PUBLIC
        Vulkan::Vulkan
        glfw
)

# Demo executable
add_executable(vk_viewer
        src/main.cpp
)

target_link_libraries(vk_viewer
        PRIVATE
        vkvw::vkvw
)

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/ShaderCompilation.cmake")
