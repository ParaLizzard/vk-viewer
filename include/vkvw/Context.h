// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// Context.h
// Owns vulkan context including instance, device, queues, VMA allocator

#pragma once
namespace vkvw
{
    class Context
    {
    public:
        Context() = default;
        ~Context();

        // Non-copyable, non-movable RAII resource ownership
        Context(const Context&) = delete;
        Context& operator=(const Context&) = delete;
        Context(Context&&) noexcept = delete;
        Context& operator=(Context&&) noexcept = delete;

    };
}
