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

if(MINGW)
    target_link_options(vk_viewer PRIVATE
            -static-libgcc
            -static-libstdc++
    )
    set(CMAKE_CXX_STANDARD_LIBRARIES "${CMAKE_CXX_STANDARD_LIBRARIES} -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic")
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/ShaderCompilation.cmake")
