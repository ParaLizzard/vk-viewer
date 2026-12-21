// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// Event.h
// Event base class

#pragma once
#include <cstdint>
#include <string>
#include <string_view>

#include "../core/CoreDefines.h"
#include "../core/Hash.h"

namespace vkvw
{

    using EventTypeID = uint32_t;
    using SubscriptionToken = uint64_t;

    class Event
    {
    public:
        virtual ~Event() = default;

        ENGINE_NODISCARD virtual EventTypeID GetEventType() const noexcept = 0;
        ENGINE_NODISCARD virtual const char* GetName() const noexcept = 0;

        bool handled = false;
    };

#define EVENT_CLASS_TYPE(TypeName) \
    static constexpr std::string_view GetStaticTypeName() noexcept { return #TypeName; } \
    static constexpr ::vkvw::EventTypeID GetStaticType() noexcept { return ::vkvw::Hash32(#TypeName); } \
    virtual ::vkvw::EventTypeID GetEventType() const noexcept override { return GetStaticType(); } \
    virtual const char* GetName() const noexcept override { return #TypeName; }
} // namespace vkvw
