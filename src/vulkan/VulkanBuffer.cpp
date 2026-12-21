// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// VulkanBuffer.cpp

#include <cstring>
#include "../include/vkvw/vulkan/VulkanBuffer.h"
#include "../../include/vkvw/vulkan/Context.h"
#include "../../include/vkvw/core/Assert.h"

namespace vkvw
{
    Buffer::Buffer(Context& context, const BufferDesc& desc) : context(context)
    {
        ENGINE_ASSERT(desc.size > 0, "Size of buffer cannot be negative");
        size = desc.size;

        VkBufferCreateInfo bufferInfo{};
        bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        bufferInfo.size = size;
        bufferInfo.usage = static_cast<VkBufferUsageFlags>(desc.usage);
        bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        bufferInfo.pNext = nullptr;

        VmaAllocationCreateInfo allocInfo{};
        if (desc.memoryUsage == MemoryUsage::GPU_ONLY)
        {
            allocInfo.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
            allocInfo.flags = 0;
        }
        else if (desc.memoryUsage == MemoryUsage::CPU_TO_GPU)
        {
            allocInfo.usage = VMA_MEMORY_USAGE_AUTO;
            allocInfo.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
        }
        else if (desc.memoryUsage == MemoryUsage::GPU_TO_CPU)
        {
            allocInfo.usage = VMA_MEMORY_USAGE_AUTO_PREFER_HOST;
            allocInfo.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT |
                VMA_ALLOCATION_CREATE_MAPPED_BIT;;
        }
        VmaAllocationInfo resultInfo{};

        // Needs at least 16 bytes alignment
        VkDeviceSize requiredAlignment = desc.minAlignment;
        if (static_cast<uint32_t>(desc.usage) & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT)
        {
            requiredAlignment = std::max<VkDeviceSize>(requiredAlignment, 16);
        }

        VkResult res = (requiredAlignment > 0)
                           ? vmaCreateBufferWithAlignment(context.Allocator(), &bufferInfo, &allocInfo,
                                                          requiredAlignment, &buffer, &allocation, &resultInfo)
                           : vmaCreateBuffer(context.Allocator(), &bufferInfo, &allocInfo,
                                             &buffer, &allocation, &resultInfo);

        ENGINE_VERIFY(res == VK_SUCCESS, "Failed to allocate VMA buffer of size {}", size);

        VkMemoryPropertyFlags memProps = 0;
        vmaGetAllocationMemoryProperties(context.Allocator(), allocation, &memProps);
        isHostCoherent = (memProps & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) != 0;
        isHostVisible = (memProps & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) != 0;

        if (resultInfo.pMappedData != nullptr)
        {
            mappedData = resultInfo.pMappedData;
            isPersistentlyMapped = true;
        }

        if (static_cast<uint32_t>(desc.usage) & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT)
        {
            VkBufferDeviceAddressInfo bufferDeviceAddressInfo{};
            bufferDeviceAddressInfo.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
            bufferDeviceAddressInfo.buffer = buffer;

            gpuAddress = vkGetBufferDeviceAddress(context.Device(), &bufferDeviceAddressInfo);

            ENGINE_ASSERT(gpuAddress != 0, "Failed to retrieve BDA address");
            ENGINE_ASSERT(gpuAddress % 16 == 0, "BDA address must be 16-byte aligned");
        }

        if (!desc.debugName.empty())
        {
            context.SetObjectName(buffer, desc.debugName);
        }
    }

    Buffer::~Buffer()
    {
        Destroy();
    }

    Buffer::Buffer(Buffer&& other) noexcept
        : context(other.context)
          , buffer(other.buffer)
          , allocation(other.allocation)
          , size(other.size)
          , gpuAddress(other.gpuAddress)
          , mappedData(other.mappedData)
          , isPersistentlyMapped(other.isPersistentlyMapped)
          , isHostCoherent(other.isHostCoherent)
          , isHostVisible(other.isHostVisible)
    {
        other.buffer = VK_NULL_HANDLE;
        other.allocation = VK_NULL_HANDLE;
        other.size = 0;
        other.gpuAddress = 0;
        other.mappedData = nullptr;
        other.isPersistentlyMapped = false;
        other.isHostCoherent = false;
        other.isHostVisible = false;
    }

    Buffer& Buffer::operator=(Buffer&& other) noexcept
    {
        if (this != &other)
        {
            ENGINE_ASSERT(&context == &other.context, "Cannot move-assign VulkanBuffer across different Contexts");
            Destroy();

            buffer = other.buffer;
            allocation = other.allocation;
            size = other.size;
            gpuAddress = other.gpuAddress;
            mappedData = other.mappedData;
            isPersistentlyMapped = other.isPersistentlyMapped;
            isHostCoherent = other.isHostCoherent;
            isHostVisible = other.isHostVisible;

            other.buffer = VK_NULL_HANDLE;
            other.allocation = VK_NULL_HANDLE;
            other.size = 0;
            other.gpuAddress = 0;
            other.mappedData = nullptr;
            other.isPersistentlyMapped = false;
            other.isHostCoherent = false;
            other.isHostVisible = false;
        }
        return *this;
    }

    void Buffer::Destroy() noexcept
    {
        if (mappedData != nullptr && !isPersistentlyMapped && allocation != VK_NULL_HANDLE)
        {
            vmaUnmapMemory(context.Allocator(), allocation);
        }
        mappedData = nullptr;
        isPersistentlyMapped = false;

        if (buffer != VK_NULL_HANDLE)
        {
            vmaDestroyBuffer(context.Allocator(), buffer, allocation);
            buffer = VK_NULL_HANDLE;
            allocation = VK_NULL_HANDLE;
        }

        size = 0;
        gpuAddress = 0;
        isHostCoherent = false;
        isHostVisible = false;
    }

    void* Buffer::Map()
    {
        if (mappedData != nullptr)
        {
            return mappedData;
        }

        VkResult result = vmaMapMemory(context.Allocator(), allocation, &mappedData);
        ENGINE_VERIFY(result == VK_SUCCESS, "Failed to map buffer memory");
        return mappedData;
    }

    void Buffer::Unmap()
    {
        if (isPersistentlyMapped || mappedData == nullptr)
        {
            return;
        }
        vmaUnmapMemory(context.Allocator(), allocation);
        mappedData = nullptr;
    }

    void Buffer::UpdateData(const void* data, VkDeviceSize dataSize, VkDeviceSize offset)
    {
        ENGINE_VERIFY(offset <= size, "UpdateData offset ({}) exceeds buffer size ({})", offset, size);
        const VkDeviceSize copySize = (dataSize == VK_WHOLE_SIZE) ? (size - offset) : dataSize;
        if (copySize == 0)
        {
            return;
        }
        ENGINE_VERIFY(data != nullptr, "UpdateData source pointer must not be null");
        ENGINE_VERIFY(offset <= size - copySize, "UpdateData out of bounds (offset={}, copySize={}, size={})",
                      offset, copySize, size);

        void* mapped = Map();
        ENGINE_VERIFY(mapped != nullptr, "Cannot copy to unmapped buffer");

        std::memcpy(static_cast<char*>(mapped) + offset, data, copySize);
        Flush(copySize, offset);
    }

    void Buffer::ReadData(void* dst, VkDeviceSize readSize, VkDeviceSize offset)
    {
        ENGINE_VERIFY(offset <= size, "ReadData offset ({}) exceeds buffer size ({})", offset, size);
        const VkDeviceSize copySize = (readSize == VK_WHOLE_SIZE) ? (size - offset) : readSize;
        if (copySize == 0)
        {
            return;
        }
        ENGINE_VERIFY(dst != nullptr, "ReadData destination pointer must not be null");
        ENGINE_VERIFY(offset <= size - copySize, "ReadData out of bounds (offset={}, copySize={}, size={})",
                      offset, copySize, size);
        ENGINE_VERIFY(isHostVisible, "Cannot read from non-host-visible buffer");

        void* mapped = Map();
        ENGINE_VERIFY(mapped != nullptr, "Cannot read from unmapped buffer");

        Invalidate(copySize, offset);
        std::memcpy(dst, static_cast<const char*>(mapped) + offset, copySize);
    }

    void Buffer::Flush(VkDeviceSize flushSize, VkDeviceSize offset)
    {
        if (isHostCoherent) return;
        VkResult res = vmaFlushAllocation(context.Allocator(), allocation, offset, flushSize);
        ENGINE_VERIFY(res == VK_SUCCESS, "Failed to flush buffer allocation");
    }

    void Buffer::Invalidate(VkDeviceSize invSize, VkDeviceSize offset)
    {
        if (isHostCoherent) return;
        VkResult res = vmaInvalidateAllocation(context.Allocator(), allocation, offset, invSize);
        ENGINE_VERIFY(res == VK_SUCCESS, "Failed to invalidate buffer allocation");
    }

    VkDescriptorBufferInfo Buffer::GetDescriptorInfo(VkDeviceSize offset, VkDeviceSize range) const noexcept
    {
        VkDescriptorBufferInfo info{};
        info.buffer = buffer;
        info.offset = offset;
        info.range = range;

        return info;
    }
} // Engine