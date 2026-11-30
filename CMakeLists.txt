# Licensed under MIT License
# Copyright (c) 2026 Martin Varga
#
# CMakeLists.txt
# Main CMake script

cmake_minimum_required(VERSION 4.00)
project(vk_viewer)

set(CMAKE_CXX_STANDARD 20)

add_executable(vk_viewer src/main.cpp
        include/vkvw/Context.h
        src/Context.cpp)
