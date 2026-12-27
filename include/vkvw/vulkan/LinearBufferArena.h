// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// LinearBufferArena.h
// Linear (bump) suballocator over a fixed byte range of a host visible buffer

#pragma once

#include "VulkanBuffer.h"
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "../core/Assert.h"

namespace vkvw
{
    /**
     * @brief Represents sub-allocated region inside a buffer
     */
    struct Slice
    {
        VkDeviceSize offset = 0;
        VkDeviceSize size = 0;
        void* ptr = nullptr;
        VkDeviceAddress gpuAddress = 0;
    };

    class LinearBufferArena
    {
    public:
        /**
         * @brief Constructs a linear arena over a subrange of an existing buffer
         *
         * @param buffer Backing VulkanBuffer. Must outlive this arena
         * @param startOffset Starting offset within buffer for this arena region
         * @param capacity Maximum size available for allocation within this arena
         */
        LinearBufferArena(Buffer& buffer, VkDeviceSize startOffset, VkDeviceSize capacity)
            : buffer(buffer), baseOffset(startOffset), capacity(capacity)
        {
        }

        void Reset() noexcept { cursor = 0; }

        /**
         *  @brief Sub-allocates an aligned block of bytes from the arena
         *
         *  @param allocSize Total size of allocated slice
         *  @param alignment Alignment size to align cursor
         *  @return Returns struct with allocation parameters
         */
        Slice Allocate(VkDeviceSize allocSize, VkDeviceSize alignment = 16)
        {
            const VkDeviceSize alignedCursor = AlignUp(cursor, alignment);
            ENGINE_VERIFY(alignedCursor <= capacity && allocSize <= capacity - alignedCursor,
                          "LinearBufferArena out of space (requested={}, offset={}, capacity={})",
                          allocSize, alignedCursor, capacity);

            const VkDeviceSize sliceOffset = baseOffset + alignedCursor;
            cursor = alignedCursor + allocSize;

            auto* baseMapped = static_cast<std::byte*>(buffer.Map());
            void* ptr = baseMapped ? (baseMapped + sliceOffset) : nullptr;
            const VkDeviceAddress addr =
                (buffer.GetDeviceAddress() != 0) ? (buffer.GetDeviceAddress() + sliceOffset) : 0;

            return Slice{
                .offset = sliceOffset,
                .size = allocSize,
                .ptr = ptr,
                .gpuAddress = addr,
            };
        }

        /**
         * @brief Allocates space and copies it into the mapped buffer memory
         *
         * @param value Object instance to copy into the allocated slice
         * @param alignment Minimum alignment in bytes (clamped to at least 16 bytes for BDA compatibility)
         * @return slice pointing to the written data
         */
        template <typename T>
        Slice Write(const T& value, VkDeviceSize alignment = alignof(T))
        {
            Slice s = Allocate(sizeof(T), std::max<VkDeviceSize>(alignment, 16));
            std::memcpy(s.ptr, &value, sizeof(T));
            return s;
        }

        // getters
        ENGINE_NODISCARD VkDeviceSize GetUsedBytes() const noexcept {return cursor - baseOffset;}
        ENGINE_NODISCARD VkDeviceSize GetCapacity() const noexcept {return capacity - baseOffset;}
    private:
        Buffer& buffer;
        VkDeviceSize baseOffset = 0;
        VkDeviceSize capacity = 0;
        VkDeviceSize cursor = 0;
    };
} // namespace vkvw