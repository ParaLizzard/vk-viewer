// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// VulkanBuffer.h
// Vulkan Buffer abstraction

#pragma once
#include <vulkan/vulkan.h>
#include "vma/vk_mem_alloc.h"
#include <string_view>
#include <span>
#include "../core/CoreDefines.h"
#include "Context.h"

namespace vkvw
{
    /**
     * @brief Specifies how is going to be the buffer used
     */
    enum class BufferUsage : uint32_t
    {
        VERTEX = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
        INDEX = VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
        UNIFORM = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
        STORAGE = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
        INDIRECT = VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
        VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
        STAGING = VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        TRANSFER_DST = VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT
    };

    ENGINE_ENUM_CLASS_FLAGS(BufferUsage)

    /**
     * @brief Specifies memory usage type
     */
    enum class MemoryUsage
    {
        GPU_ONLY,
        CPU_TO_GPU,
        GPU_TO_CPU
    };

    /**
    * @brief Describes the created buffer
    */
    struct BufferDesc
    {
        std::string_view debugName;
        VkDeviceSize size = 0;
        VkDeviceSize minAlignment = 0;
        BufferUsage usage = BufferUsage::STORAGE;
        MemoryUsage memoryUsage = MemoryUsage::GPU_ONLY;
    };

    class Buffer
    {
    public:
        Buffer(Context& device, const BufferDesc& desc);
        ~Buffer();

        ENGINE_NON_COPYABLE(Buffer);
        Buffer(Buffer&& other) noexcept;
        Buffer& operator=(Buffer&& other) noexcept;

        /**
         *  @brief Copies and flushes the given data
         *
         *  @param data Data to update
         *  @param size Size of the data
         *  @param offset offset of the data
         */
        void UpdateData(const void* data, VkDeviceSize size, VkDeviceSize offset = 0);

        /**
         *  @brief Readbacks specified size of bytes to the destination CPU pointer
         *
         *  @param dst Destination of the read data
         *  @param readSize Size of the read data
         *  @param offset offset of the read data
         */
        void ReadData(void* dst, VkDeviceSize readSize, VkDeviceSize offset = 0);

        void* Map();
        void Unmap();
        void Flush(VkDeviceSize size = VK_WHOLE_SIZE, VkDeviceSize offset = 0);
        void Invalidate(VkDeviceSize invSize, VkDeviceSize offset);

        VkDescriptorBufferInfo GetDescriptorInfo(VkDeviceSize offset = 0,
                                                 VkDeviceSize range = VK_WHOLE_SIZE) const noexcept;

        ENGINE_NODISCARD VkBuffer GetHandle() const noexcept { return buffer; }
        ENGINE_NODISCARD VkDeviceSize GetSize() const noexcept { return size; }
        ENGINE_NODISCARD VkDeviceAddress GetDeviceAddress() const noexcept { return gpuAddress; }

    private:
        void Destroy() noexcept;

        Context& context;
        VkBuffer buffer = VK_NULL_HANDLE;
        VmaAllocation allocation = VK_NULL_HANDLE;
        VkDeviceSize size = 0;
        VkDeviceAddress gpuAddress = 0;
        void* mappedData = nullptr;
        bool isPersistentlyMapped = false;
        bool isHostCoherent = false;
        bool isHostVisible = false;
    };
}