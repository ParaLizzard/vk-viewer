// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// VulkanBindlessManager.h

#include "../../include/vkvw/vulkan/VulkanBindlessManager.h"

#include "vkvw/core/Assert.h"
#include "vkvw/vulkan/Context.h"
#include "vkvw/vulkan/VulkanImage.h"
#include "vkvw/vulkan/VulkanSampler.h"
#include "vkvw/vulkan/VulkanUtils.h"

namespace vkvw
{
    BindlessManager::BindlessManager(Context& context, Sampler& samplers, const BindlessConfig& config)
        : context(context), config(config)
    {
        auto& caps = context.GetCapabilities();
        bool hasRayQuery = caps.rayQuery;

        this->config.maxSampledImages = std::min(config.maxSampledImages, caps.maxDescriptorSetSampledImages);
        this->config.maxStorageImages = std::min(config.maxStorageImages, caps.maxDescriptorSetStorageImages);
        this->config.maxAccelerationStructures = context.GetCapabilities().rayQuery
                                                     ? std::min(config.maxAccelerationStructures,
                                                                caps.maxDescriptorSetAccelerationStructures)
                                                     : 0;

        uint32_t samplerCount = samplers.GetImmutableSamplers().size();

        std::vector<VkDescriptorPoolSize> poolSizes = {
            {VK_DESCRIPTOR_TYPE_SAMPLER, samplerCount},
            {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, this->config.maxSampledImages},
            {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, this->config.maxStorageImages}
        };
        if (hasRayQuery && this->config.maxAccelerationStructures > 0)
        {
            poolSizes.push_back({
                VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, this->config.maxAccelerationStructures
            });
        }

        VkDescriptorPoolCreateInfo poolInfo{};
        poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        poolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT |
            VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT;
        poolInfo.maxSets = 1;
        poolInfo.poolSizeCount = poolSizes.size();
        poolInfo.pPoolSizes = poolSizes.data();
        poolInfo.pNext = nullptr;
        VkResult res = vkCreateDescriptorPool(context.Device(), &poolInfo, nullptr, &descriptorPool);
        ENGINE_VERIFY(res == VK_SUCCESS, "Failed to create bindless descriptor pool");

        std::array<VkDescriptorSetLayoutBinding, 4> bindings{};
        std::array<VkDescriptorBindingFlags, 4> bindingFlags{};
        uint32_t bindingCount = 3;

        bindings[0].binding = 0;
        bindings[0].descriptorCount = samplerCount;
        bindings[0].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
        bindings[0].stageFlags = VK_SHADER_STAGE_ALL;
        bindings[0].pImmutableSamplers = samplers.GetImmutableSamplers().data();
        bindingFlags[0] = 0;

        bindings[1].binding = 1;
        bindings[1].descriptorCount = this->config.maxSampledImages;
        bindings[1].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
        bindings[1].stageFlags = VK_SHADER_STAGE_ALL;
        bindingFlags[1] = VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT |
            VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT |
            VK_DESCRIPTOR_BINDING_UPDATE_UNUSED_WHILE_PENDING_BIT;

        bindings[2].binding = 2;
        bindings[2].descriptorCount = this->config.maxStorageImages;
        bindings[2].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
        bindings[2].stageFlags = VK_SHADER_STAGE_ALL;
        bindingFlags[2] = VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT |
            VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT |
            VK_DESCRIPTOR_BINDING_UPDATE_UNUSED_WHILE_PENDING_BIT;

        if (hasRayQuery && this->config.maxAccelerationStructures > 0)
        {
            bindings[3].binding = 3;
            bindings[3].descriptorCount = this->config.maxAccelerationStructures;
            bindings[3].descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;
            bindings[3].stageFlags = VK_SHADER_STAGE_ALL;
            bindingFlags[3] = VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT |
                VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT |
                VK_DESCRIPTOR_BINDING_UPDATE_UNUSED_WHILE_PENDING_BIT;
            bindingCount = 4;
        }

        VkDescriptorSetLayoutBindingFlagsCreateInfo flagsInfo{};
        flagsInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO;
        flagsInfo.bindingCount = bindingCount;
        flagsInfo.pBindingFlags = bindingFlags.data();

        VkDescriptorSetLayoutCreateInfo layoutInfo{};
        layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        layoutInfo.pNext = &flagsInfo;
        layoutInfo.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT;
        layoutInfo.bindingCount = bindingCount;
        layoutInfo.pBindings = bindings.data();

        res = vkCreateDescriptorSetLayout(context.Device(), &layoutInfo, nullptr, &setLayout);
        ENGINE_VERIFY(res == VK_SUCCESS, "Failed to create bindless descriptor set layout");

        VkDescriptorSetAllocateInfo allocInfo{};
        allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        allocInfo.descriptorPool = descriptorPool;
        allocInfo.descriptorSetCount = 1;
        allocInfo.pSetLayouts = &setLayout;

        res = vkAllocateDescriptorSets(context.Device(), &allocInfo, &descriptorSet);
        ENGINE_VERIFY(res == VK_SUCCESS, "Failed to allocate bindless descriptor set");

        sampledImagePool.Init(this->config.maxSampledImages, this->config.framesInFlight);
        storageImagePool.Init(this->config.maxStorageImages, this->config.framesInFlight);
        accelStructPool.Init(this->config.maxAccelerationStructures, this->config.framesInFlight);

        ImageDesc fallbackDesc{};
        fallbackDesc.extent = {1, 1, 1};
        fallbackDesc.viewType = VK_IMAGE_VIEW_TYPE_2D;
        fallbackDesc.imageType = VK_IMAGE_TYPE_2D;
        fallbackDesc.format = VK_FORMAT_R8G8B8A8_UNORM;
        fallbackDesc.aspectFlags = VK_IMAGE_ASPECT_COLOR_BIT;
        fallbackDesc.mipLevels = 1;
        fallbackDesc.arrayLayers = 1;
        fallbackDesc.samples = VK_SAMPLE_COUNT_1_BIT;
        fallbackDesc.tiling = VK_IMAGE_TILING_OPTIMAL;
        fallbackDesc.memoryUsage = VMA_MEMORY_USAGE_AUTO;
        fallbackDesc.flags = 0;

        fallbackDesc.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        fallbackSampledImage = std::make_unique<Image>(context, fallbackDesc);

        fallbackDesc.usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        fallbackStorageImage = std::make_unique<Image>(context, fallbackDesc);

        VkImageSubresourceRange fullRange{
            .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
            .baseMipLevel = 0,
            .levelCount = 1,
            .baseArrayLayer = 0,
            .layerCount = 1
        };

        context.submitImmediate([&](VkCommandBuffer cmd)
        {
            Utils::TransitionLayout(
                cmd, fallbackSampledImage->GetHandle(),
                VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT, 0,
                VK_PIPELINE_STAGE_2_CLEAR_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                fullRange);

            Utils::TransitionLayout(
                cmd, fallbackStorageImage->GetHandle(),
                VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT, 0,
                VK_PIPELINE_STAGE_2_CLEAR_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                fullRange);

            VkClearColorValue magenta = {{1.0f, 0.0f, 1.0f, 1.0f}};
            VkClearColorValue black = {{0.0f, 0.0f, 0.0f, 0.0f}};
            vkCmdClearColorImage(cmd, fallbackSampledImage->GetHandle(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &magenta,
                                 1, &fullRange);
            vkCmdClearColorImage(cmd, fallbackStorageImage->GetHandle(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &black,
                                 1, &fullRange);

            Utils::TransitionLayout(
                cmd, fallbackSampledImage->GetHandle(),
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                VK_PIPELINE_STAGE_2_CLEAR_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                fullRange);

            Utils::TransitionLayout(
                cmd, fallbackStorageImage->GetHandle(),
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL,
                VK_PIPELINE_STAGE_2_CLEAR_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
                fullRange);
        });

        WriteImageDescriptor(1, InvalidBindlessIndex, fallbackSampledImage->GetView(),
                             VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        WriteImageDescriptor(2, InvalidBindlessIndex, fallbackStorageImage->GetView(), VK_IMAGE_LAYOUT_GENERAL);
    }

    BindlessManager::~BindlessManager()
    {
        vkDeviceWaitIdle(context.Device());

        if (setLayout != VK_NULL_HANDLE)
        {
            vkDestroyDescriptorSetLayout(context.Device(), setLayout, nullptr);
        }

        if (descriptorPool != VK_NULL_HANDLE)
        {
            vkDestroyDescriptorPool(context.Device(), descriptorPool, nullptr);
        }
    }

    void BindlessManager::FlushFrameSlotLocked(uint32_t frameSlot)
    {
        for (auto index : sampledImagePool.deferredFrees[frameSlot])
        {
            WriteImageDescriptor(1, index, fallbackSampledImage->GetView(),
                                 VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        }

        for (auto index : storageImagePool.deferredFrees[frameSlot])
        {
            WriteImageDescriptor(2, index, fallbackStorageImage->GetView(),
                                 VK_IMAGE_LAYOUT_GENERAL);
        }

        sampledImagePool.FlushFrame(frameSlot);
        storageImagePool.FlushFrame(frameSlot);
        accelStructPool.FlushFrame(frameSlot);
    }

    void BindlessManager::BeginFrame(uint32_t frameIndex)
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        currentFrameSlot = frameIndex % config.framesInFlight;
        FlushFrameSlotLocked(currentFrameSlot);
    }

    void BindlessManager::SetFramesInFlight(uint32_t framesInFlight)
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        if (framesInFlight == 0 || framesInFlight == config.framesInFlight)
        {
            return;
        }

        vkDeviceWaitIdle(context.Device());
        for (uint32_t i = 0; i < config.framesInFlight; ++i)
        {
            FlushFrameSlotLocked(i);
        }

        config.framesInFlight = framesInFlight;
        sampledImagePool.deferredFrees.resize(framesInFlight);
        storageImagePool.deferredFrees.resize(framesInFlight);
        accelStructPool.deferredFrees.resize(framesInFlight);
        currentFrameSlot = 0;
    }

    uint32_t BindlessManager::RegisterSampledImage(Image& image, VkImageLayout layout)
    {
        const uint32_t index = RegisterSampledImageView(image.GetView(), layout);
        image.SetBindlessIndex(index);
        return index;
    }

    uint32_t BindlessManager::RegisterSampledImageView(VkImageView view, VkImageLayout layout)
    {
        std::lock_guard<std::mutex> lock(stateMutex);

        uint32_t idx = sampledImagePool.Allocate();
        if (idx == InvalidBindlessIndex)
        {
            LOG_ERROR("Bindless", "Sampled image pool was exhausted");
            return InvalidBindlessIndex;
        }

        WriteImageDescriptor(1, idx, view, layout);

        return idx;
    }

    uint32_t BindlessManager::RegisterStorageImage(Image& image, VkImageLayout layout)
    {
        const uint32_t index = RegisterStorageImageView(image.GetView(), layout);
        image.SetBindlessIndex(index);
        return index;
    }

    uint32_t BindlessManager::RegisterStorageImageView(VkImageView view, VkImageLayout layout)
    {
        std::lock_guard<std::mutex> lock(stateMutex);

        uint32_t idx = storageImagePool.Allocate();
        if (idx == InvalidBindlessIndex)
        {
            LOG_ERROR("Bindless", "Storage image pool was exhausted");
            return InvalidBindlessIndex;
        }

        WriteImageDescriptor(2, idx, view, layout);

        return idx;
    }

    void BindlessManager::UpdateSampledImage(uint32_t index, VkImageView view, VkImageLayout layout)
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        ENGINE_ASSERT(index > 0 && index < sampledImagePool.capacity /*&& isAllocated */,
                      "Sampled image index in update is not valid");

        WriteImageDescriptor(1, index, view, layout);
    }

    void BindlessManager::UpdateStorageImage(uint32_t index, VkImageView view, VkImageLayout layout)
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        ENGINE_ASSERT(index > 0 && index < storageImagePool.capacity /*&& isAllocated */,
                      "Storage image index in update is not valid");

        WriteImageDescriptor(2, index, view, layout);
    }

    uint32_t BindlessManager::RegisterAccelerationStructure(VkAccelerationStructureKHR tlas)
    {
        ENGINE_ASSERT(context.GetCapabilities().rayQuery, "Device does not support ray query");

        std::lock_guard<std::mutex> lock(stateMutex);

        uint32_t idx = accelStructPool.Allocate();
        if (idx == InvalidBindlessIndex)
        {
            LOG_ERROR("Bindless", "Acceleration structure pool was exhausted");
            return InvalidBindlessIndex;
        }

        VkWriteDescriptorSetAccelerationStructureKHR asWrite{};
        asWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR;
        asWrite.accelerationStructureCount = 1;
        asWrite.pAccelerationStructures = &tlas;

        VkWriteDescriptorSet write{};
        write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.pNext = &asWrite;
        write.dstSet = descriptorSet;
        write.dstBinding = 3;
        write.dstArrayElement = idx;
        write.descriptorCount = 1;
        write.descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;

        vkUpdateDescriptorSets(context.Device(), 1, &write, 0, nullptr);

        return idx;
    }

    void BindlessManager::UnregisterSampledImage(uint32_t index)
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        if (index == InvalidBindlessIndex) return;

        sampledImagePool.DeferFree(index, currentFrameSlot);
    }

    void BindlessManager::UnregisterStorageImage(uint32_t index)
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        if (index == InvalidBindlessIndex) return;

        storageImagePool.DeferFree(index, currentFrameSlot);
    }

    void BindlessManager::UnregisterAccelerationStructure(uint32_t index)
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        if (index == InvalidBindlessIndex) return;

        accelStructPool.DeferFree(index, currentFrameSlot);
    }

    void BindlessManager::Bind(VkCommandBuffer cmd, VkPipelineBindPoint bindPoint, VkPipelineLayout layout)
    {
        vkCmdBindDescriptorSets(cmd, bindPoint, layout, 0, 1, &descriptorSet, 0, nullptr);
    }

    void BindlessManager::SlotPool::Init(uint32_t maxCount, uint32_t framesInFlight)
    {
        capacity = maxCount;
        nextFresh = 1;
        freeList.clear();
        deferredFrees.resize(framesInFlight);
    }

    uint32_t BindlessManager::SlotPool::Allocate()
    {
        if (freeList.empty())
        {
            if (nextFresh >= capacity) return InvalidBindlessIndex;
            return nextFresh++;
        }

        uint32_t idx = freeList.back();
        freeList.pop_back();

        return idx;
    }

    void BindlessManager::SlotPool::DeferFree(uint32_t index, uint32_t frameSlot)
    {
        ENGINE_ASSERT(
            std::find(deferredFrees[frameSlot].begin(), deferredFrees[frameSlot].end(), index) == deferredFrees[
                frameSlot].end(), "Resource has been double freed!");

        deferredFrees[frameSlot].push_back(index);
    }

    void BindlessManager::SlotPool::FlushFrame(uint32_t frameSlot)
    {
        auto& bucket = deferredFrees[frameSlot];
        freeList.insert(freeList.end(), bucket.begin(), bucket.end());
        bucket.clear();
    }

    void BindlessManager::WriteImageDescriptor(uint32_t binding, uint32_t index, VkImageView view, VkImageLayout layout)
    {
        VkDescriptorImageInfo desc{};
        desc.sampler = nullptr;
        desc.imageView = view;
        desc.imageLayout = layout;

        VkWriteDescriptorSet write{};
        write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstBinding = binding;
        write.dstSet = descriptorSet;
        write.dstArrayElement = index;
        write.descriptorCount = 1;
        write.descriptorType = binding == 1 ? VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE : VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
        write.pImageInfo = &desc;

        vkUpdateDescriptorSets(context.Device(), 1, &write, 0, nullptr);
    }
}