// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// VulkanBindlessManager.h
// Vulkan Bindless resource manager

#pragma once

#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>
#include <vulkan/vulkan.h>

#include "vkvw/core/CoreDefines.h"

namespace vkvw
{
    class Context;
    class Image;
    class Sampler;

    inline constexpr uint32_t InvalidBindlessIndex = 0;

    struct BindlessConfig
    {
        uint32_t maxSampledImages = 16384;
        uint32_t maxStorageImages = 4096;
        uint32_t maxAccelerationStructures = 256;
        uint32_t framesInFlight = 2;
    };

    struct BindlessPoolStats
    {
        uint32_t used = 0;
        uint32_t capacity = 0;
    };

    struct BindlessStats
    {
        BindlessPoolStats sampled;
        BindlessPoolStats storage;
        BindlessPoolStats accelerationStructures;
    };

    class BindlessManager
    {
    public:
        BindlessManager(Context& context, Sampler& samplers, const BindlessConfig& config = {});
        ~BindlessManager();

        ENGINE_NON_COPYABLE(BindlessManager)
        ENGINE_NON_MOVABLE(BindlessManager)

        /**
         *  @brief Forwards current frame slot, processes resource slot frees and puts back the freed slots
         *
         *  @param frameIndex Current index of a frame
         */
        void BeginFrame(uint32_t frameIndex);
        void SetFramesInFlight(uint32_t framesInFlight);

        /**
         *  @brief Registers single sampled image to bindless descriptor set
         *
         *  @param image Sampled image to register
         *  @param layout Layout to transition to before registration
         *  @return Bindless index
         */
        ENGINE_NODISCARD uint32_t RegisterSampledImage(Image& image,
                                                       VkImageLayout layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);


        ENGINE_NODISCARD uint32_t RegisterSampledImageView(VkImageView view,
                                                           VkImageLayout layout =
                                                               VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

        /**
       *  @brief Registers single storage image to bindless descriptor set
       *
       *  @param image Storage image to register
       *  @param layout Layout to transition to before registration
       *  @return Bindless index
       */
        ENGINE_NODISCARD uint32_t RegisterStorageImage(Image& image,
                                                       VkImageLayout layout = VK_IMAGE_LAYOUT_GENERAL);
        ENGINE_NODISCARD uint32_t RegisterStorageImageView(VkImageView view,
                                                           VkImageLayout layout = VK_IMAGE_LAYOUT_GENERAL);

        void UpdateSampledImage(uint32_t index, VkImageView view,
                                VkImageLayout layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        void UpdateStorageImage(uint32_t index, VkImageView view,
                                VkImageLayout layout = VK_IMAGE_LAYOUT_GENERAL);

        /**
         *  @brief Registers single acceleration structure to bindless descriptor set
         *
         *  @param tlas Acceleration structure to register
         *  @return Bindless index
         */
        ENGINE_NODISCARD uint32_t RegisterAccelerationStructure(VkAccelerationStructureKHR tlas);

        void UnregisterSampledImage(uint32_t index);
        void UnregisterStorageImage(uint32_t index);
        void UnregisterAccelerationStructure(uint32_t index);

        /**
         *  @brief Binds descriptor set
         *
         *  @param cmd CommandBuffer to write commands to
         *  @param bindPoint Pipeline point in which bindless descriptor set is going to be binded
         *  @param layout Pipeline layout in which the descriptor is going to be
         */
        void Bind(VkCommandBuffer cmd, VkPipelineBindPoint bindPoint, VkPipelineLayout layout);

        ENGINE_NODISCARD VkDescriptorSetLayout GetLayout() const noexcept { return setLayout; }
        ENGINE_NODISCARD VkDescriptorSet GetDescriptorSet() const noexcept { return descriptorSet; }
        ENGINE_NODISCARD BindlessStats GetStats() const noexcept
        {
            std::lock_guard<std::mutex> lock(stateMutex);
            BindlessStats bindlessStats;
            bindlessStats.sampled.used = (sampledImagePool.nextFresh - 1) - sampledImagePool.freeList.size();
            bindlessStats.sampled.capacity = sampledImagePool.capacity;
            bindlessStats.storage.used = (storageImagePool.nextFresh - 1) - sampledImagePool.freeList.size();
            bindlessStats.storage.capacity = storageImagePool.capacity;
            bindlessStats.accelerationStructures.used = (accelStructPool.nextFresh - 1) - accelStructPool.freeList.size();
            bindlessStats.accelerationStructures.capacity = accelStructPool.capacity;

            return bindlessStats;
        }
    private:
        /**
         *  @brief Represents free-list allocator for bindless descriptor indices with frame-delayed recycling
         *
         *  Slot 0 is permanently reserved as InvalidBindlessIndex
         *  Valid allocations start at index 0
         */
        struct SlotPool
        {
            uint32_t capacity = 0;
            uint32_t nextFresh = 1;
            std::vector<uint32_t> freeList;
            std::vector<std::vector<uint32_t>> deferredFrees;

            void Init(uint32_t maxCount, uint32_t framesInFlight);
            uint32_t Allocate();
            void DeferFree(uint32_t index, uint32_t frameSlot);
            void FlushFrame(uint32_t frameSlot);
        };

        void WriteImageDescriptor(uint32_t binding, uint32_t index, VkImageView view, VkImageLayout layout);
        void FlushFrameSlotLocked(uint32_t frameSlot);

        Context& context;
        BindlessConfig config;
        uint32_t currentFrameSlot = 0;

        VkDescriptorPool descriptorPool = VK_NULL_HANDLE;
        VkDescriptorSetLayout setLayout = VK_NULL_HANDLE;
        VkDescriptorSet descriptorSet = VK_NULL_HANDLE;

        std::unique_ptr<Image> fallbackSampledImage;
        std::unique_ptr<Image> fallbackStorageImage;

        mutable std::mutex stateMutex;
        SlotPool sampledImagePool;
        SlotPool storageImagePool;
        SlotPool accelStructPool;
    };
} // namespace vkvw