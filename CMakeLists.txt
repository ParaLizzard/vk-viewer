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

get_filename_component(VULKAN_SDK_ROOT "${Vulkan_INCLUDE_DIRS}/.." ABSOLUTE)

# Locate slangc inside the installed Vulkan SDK
find_program(SLANGC_EXECUTABLE slangc
        HINTS "${VULKAN_SDK_ROOT}/Bin" "${VULKAN_SDK_ROOT}/bin"
)

find_library(SLANG_LIBRARY
        NAMES slang libslang
        HINTS "${VULKAN_SDK_ROOT}/Lib" "${VULKAN_SDK_ROOT}/lib"
        REQUIRED
)

if(WIN32)
    find_file(SLANG_DLL
            NAMES slang.dll
            HINTS "${VULKAN_SDK_ROOT}/Bin" "${VULKAN_SDK_ROOT}/bin"
    )
    find_file(SLANG_GLSLANG_DLL
            NAMES slang-glslang.dll
            HINTS "${VULKAN_SDK_ROOT}/Bin" "${VULKAN_SDK_ROOT}/bin"
    )
endif()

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

# Fetch git ImGui if not available
FetchContent_Declare(
        imgui
        GIT_REPOSITORY https://github.com/ocornut/imgui.git
        GIT_TAG        docking
        GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(imgui)

add_library(imgui STATIC
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_vulkan.cpp
)

target_include_directories(imgui PUBLIC
        ${imgui_SOURCE_DIR}
        ${imgui_SOURCE_DIR}/backends
)

target_link_libraries(imgui PUBLIC
        glfw
        Vulkan::Vulkan
)

file(GLOB_RECURSE VKVW_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)
list(FILTER VKVW_SOURCES EXCLUDE REGEX "/src/main\\.cpp$")

file(GLOB_RECURSE VKVW_HEADERS CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/include/vkvw/*.h"
)

add_library(vkvw STATIC ${VKVW_SOURCES})
add_library(vkvw::vkvw ALIAS vkvw)

target_sources(vkvw
        PUBLIC
        FILE_SET HEADERS
        BASE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/include"
        FILES ${VKVW_HEADERS}
)

target_link_libraries(vkvw
        PUBLIC
        Vulkan::Vulkan
        glfw
        "${SLANG_LIBRARY}"
)

if(MSVC)
    target_compile_options(vkvw PUBLIC /Zc:preprocessor)
endif()

# Demo executable
add_executable(vk_viewer
        src/main.cpp
)

target_link_libraries(vk_viewer
        PRIVATE
        vkvw::vkvw
)

if(WIN32)
    if(SLANG_DLL)
        add_custom_command(TARGET vk_viewer POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${SLANG_DLL}"
                "$<TARGET_FILE_DIR:vk_viewer>/slang.dll"
        )
    endif()
    if(SLANG_GLSLANG_DLL)
        add_custom_command(TARGET vk_viewer POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${SLANG_GLSLANG_DLL}"
                "$<TARGET_FILE_DIR:vk_viewer>/slang-glslang.dll"
        )
    endif()
endif()

if(MINGW)
    target_link_options(vk_viewer PRIVATE
            -static-libgcc
            -static-libstdc++
    )
    get_filename_component(MINGW_BIN_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
    add_custom_command(TARGET vk_viewer POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${MINGW_BIN_DIR}/libwinpthread-1.dll"
            "$<TARGET_FILE_DIR:vk_viewer>/libwinpthread-1.dll"
    )
endif()

target_compile_definitions(vkvw
        PUBLIC
        VKVW_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets"
)

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/ShaderCompilation.cmake")
