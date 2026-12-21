// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// Context.cpp

#define VMA_IMPLEMENTATION
#include <vma/vk_mem_alloc.h>

#include "../../include/vkvw/vulkan/Context.h"

#include <iostream>
#include <string_view>
#include <unordered_set>
#include <array>
#include <type_traits>


namespace vkvw
{
    Context::~Context()
    {
        if (device != VK_NULL_HANDLE)
        {
            vkDeviceWaitIdle(device);

            if (immediateFence != VK_NULL_HANDLE)
                vkDestroyFence(device, immediateFence, nullptr);
            if (immediateBuffer != VK_NULL_HANDLE)
                vkFreeCommandBuffers(device, commandPool, 1, &immediateBuffer);
            if (allocator != VK_NULL_HANDLE)
                vmaDestroyAllocator(allocator);
            if (commandPool != VK_NULL_HANDLE)
                vkDestroyCommandPool(device, commandPool, nullptr);

            vkDestroyDevice(device, nullptr);
        }

        if (instance != VK_NULL_HANDLE)
        {
            if (surface != VK_NULL_HANDLE)
                vkDestroySurfaceKHR(instance, surface, nullptr);

            if (debugMessenger != VK_NULL_HANDLE)
            {
                extFn.pfnDestroyDebugMessenger(instance, debugMessenger, nullptr);
            }

            vkDestroyInstance(instance, nullptr);
        }
    }

    template <typename FeatureStruct>
    bool Context::hasFeatureList(
        const FeatureStruct& supported,
        std::type_identity_t<FeatureList<FeatureStruct>> required)
    {
        for (auto feature : required)
        {
            if (supported.*feature == VK_FALSE)
            {
                return false;
            }
        }

        return true;
    }

    template <typename FeatureStruct>
    void Context::enableFeatureList(
        FeatureStruct& featureList,
        std::type_identity_t<FeatureList<FeatureStruct>> enable)
    {
        for (auto feature : enable)
        {
            featureList.*feature = VK_TRUE;
        }
    }

    bool Context::Init(Window& window, bool enableValidation)
    {
        if (!CreateInstance(window, enableValidation)) return false;

        // Load debug messenger functions
        LoadInstanceProc(instance, extFn.pfnCreateDebugMessenger, "vkCreateDebugUtilsMessengerEXT");
        LoadInstanceProc(instance, extFn.pfnDestroyDebugMessenger, "vkDestroyDebugUtilsMessengerEXT");

        window.CreateVulkanSurface(instance, surface);

        if (!CreatePhysicalDevice()) return false;

        if (!CreateLogicalDevice()) return false;

        LoadExtensionFunctions();

        if (enableValidation && !CreateDebugMessenger()) return false;

        if (!CreateCommandPool()) return false;

        CreateQueues();

        if (!CreateAllocator()) return false;

        return true;
    }

    bool Context::CreateDebugMessenger()
    {
        VkDebugUtilsMessengerCreateInfoEXT createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
        createInfo.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT |
            VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT |
            VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
            VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;

        createInfo.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
            VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
            VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;

        createInfo.pfnUserCallback = [](VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
                                        VkDebugUtilsMessageTypeFlagsEXT messageTypes,
                                        const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
                                        void* pUserData) -> VkBool32
        {
            std::cerr << pCallbackData->pMessage << std::endl;

            return VK_FALSE;
        };
        createInfo.pUserData = nullptr;
        createInfo.pNext = nullptr;

        if (extFn.pfnCreateDebugMessenger(instance, &createInfo, nullptr, &debugMessenger) != VK_SUCCESS)
        {
            return false;
        }

        return true;
    }

    bool Context::CreateAllocator()
    {
        VmaAllocatorCreateInfo allocatorInfo{};
        allocatorInfo.vulkanApiVersion = VK_API_VERSION_1_3;
        allocatorInfo.device = device;
        allocatorInfo.physicalDevice = physicalDevice;
        allocatorInfo.instance = instance;
        allocatorInfo.flags = VMA_ALLOCATOR_CREATE_EXT_MEMORY_BUDGET_BIT |
            VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT;

        if (vmaCreateAllocator(&allocatorInfo, &allocator) != VK_SUCCESS)
        {
            return false;
        }

        return true;
    }

    bool Context::CreateInstance(Window& window, bool enableValidation)
    {
        VkInstanceCreateInfo instanceInfo{};
        instanceInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;

        VkApplicationInfo appInfo{};
        appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
        appInfo.pApplicationName = "vk-viewer";
        appInfo.apiVersion = VK_API_VERSION_1_3;
        appInfo.pEngineName = "Viewer engine";
        appInfo.engineVersion = VK_MAKE_VERSION(0, 1, 0);
        appInfo.pNext = nullptr;

        instanceInfo.pApplicationInfo = &appInfo;

        std::vector<const char*> extensions;
        window.EnumerateRequiredInstanceExtensions(extensions);

        if (enableValidation)
        {
            extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
        }

        std::vector<const char*> layers;

        if (enableValidation)
        {
            layers.push_back("VK_LAYER_KHRONOS_validation");
        }

        instanceInfo.enabledExtensionCount = extensions.size();
        instanceInfo.enabledLayerCount = layers.size();
        instanceInfo.ppEnabledExtensionNames = extensions.data();
        instanceInfo.ppEnabledLayerNames = layers.data();
        instanceInfo.flags = 0;
        instanceInfo.pNext = nullptr;

        if (vkCreateInstance(&instanceInfo, nullptr, &instance) != VK_SUCCESS)
        {
            return false;
        }

        return true;
    }

    bool Context::CreatePhysicalDevice()
    {
        uint32_t deviceCount;
        vkEnumeratePhysicalDevices(instance, &deviceCount, nullptr);
        physicalDevices.resize(deviceCount);
        vkEnumeratePhysicalDevices(instance, &deviceCount, physicalDevices.data());

        uint32_t maxScore = 0;
        for (VkPhysicalDevice pDevice : physicalDevices)
        {
            uint32_t deviceScore = 0;

            uint32_t familyCount = 0;
            vkGetPhysicalDeviceQueueFamilyProperties(pDevice, &familyCount, nullptr);
            std::vector<VkQueueFamilyProperties> queueFamilyProperties(familyCount);
            vkGetPhysicalDeviceQueueFamilyProperties(pDevice, &familyCount, queueFamilyProperties.data());

            QueueFamilyIndices tempIndices;
            for (int i = 0; i < familyCount; i++)
            {
                bool bSupportGraphics = queueFamilyProperties[i].queueFlags & VK_QUEUE_GRAPHICS_BIT;

                VkBool32 supportsPresent = VK_FALSE;
                vkGetPhysicalDeviceSurfaceSupportKHR(pDevice, i, surface, &supportsPresent);

                if (bSupportGraphics && supportsPresent == VK_TRUE)
                {
                    tempIndices.graphicsFamily = i;
                    tempIndices.presentFamily = i;
                    deviceScore += 100;
                    break;
                }

                if (bSupportGraphics && !tempIndices.graphicsFamily.has_value())
                {
                    tempIndices.graphicsFamily = i;
                }

                if (supportsPresent == VK_TRUE && !tempIndices.presentFamily.has_value())
                {
                    tempIndices.presentFamily = i;
                }
            }

            if (!tempIndices.isComplete())
            {
                continue;
            }

            VkPhysicalDeviceProperties deviceProps = GetPhysicalDeviceProps(pDevice);
            if (deviceProps.apiVersion < GetMinimalApiVersion())
            {
                continue;
            }

            if (deviceProps.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU)
            {
                deviceScore += 1000;
            }
            else if (deviceProps.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU)
            {
                deviceScore += 200;
            }

            uint32_t extensionCount = 0;
            vkEnumerateDeviceExtensionProperties(pDevice, nullptr, &extensionCount, nullptr);
            std::vector<VkExtensionProperties> availableExtensions(extensionCount);
            vkEnumerateDeviceExtensionProperties(pDevice, nullptr, &extensionCount, availableExtensions.data());

            std::unordered_set<std::string_view> availableExtSet;
            for (const auto& ext : availableExtensions)
            {
                availableExtSet.insert(ext.extensionName);
            }

            bool hasAllRequiredExts = true;
            for (const char* reqExt : requiredExtensions)
            {
                if (!availableExtSet.contains(reqExt))
                {
                    hasAllRequiredExts = false;
                    break;
                }
            }
            if (!hasAllRequiredExts)
            {
                continue;
            }

            VkPhysicalDeviceVulkan11Features supported11{
                .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES
            };
            VkPhysicalDeviceVulkan12Features supported12{
                .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES
            };
            VkPhysicalDeviceVulkan13Features supported13{
                .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES
            };
            VkPhysicalDeviceFeatures2 supportedFeats2{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};

            supportedFeats2.pNext = &supported11;
            supported11.pNext = &supported12;
            supported12.pNext = &supported13;
            void** tailNext = &supported13.pNext;

            // Chained if supported
            VkPhysicalDeviceMeshShaderFeaturesEXT supportedMesh{
                .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MESH_SHADER_FEATURES_EXT
            };
            if (availableExtSet.contains(VK_EXT_MESH_SHADER_EXTENSION_NAME))
            {
                *tailNext = &supportedMesh;
                tailNext = &supportedMesh.pNext;
            }

            // Chained if supported
            VkPhysicalDeviceRayQueryFeaturesKHR supportedRayQuery{
                .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR
            };
            VkPhysicalDeviceAccelerationStructureFeaturesKHR supportedAccelStruct{
                .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR
            };
            if (availableExtSet.contains(VK_KHR_RAY_QUERY_EXTENSION_NAME) &&
                availableExtSet.contains(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME))
            {
                *tailNext = &supportedRayQuery;
                tailNext = &supportedRayQuery.pNext;
                *tailNext = &supportedAccelStruct;
                tailNext = &supportedAccelStruct.pNext;
            }

            vkGetPhysicalDeviceFeatures2(pDevice, &supportedFeats2);

            if (!hasFeatureList(supportedFeats2.features, vulkanFeatures) ||
                !hasFeatureList(supported11, vulkanFeatures11) ||
                !hasFeatureList(supported12, vulkanFeatures12) ||
                !hasFeatureList(supported13, vulkanFeatures13))
            {
                continue;
            }

            DeviceCapabilities tempCaps{};
            std::vector<const char*> tempEnabledExts = requiredExtensions;

            if (availableExtSet.contains(VK_EXT_MESH_SHADER_EXTENSION_NAME) &&
                hasFeatureList(supportedMesh, optionalMeshFeatures))
            {
                tempCaps.meshShaders = true;
                tempEnabledExts.push_back(VK_EXT_MESH_SHADER_EXTENSION_NAME);
                deviceScore += 150;
            }

            // Acceleration structures and deferred host operations are also added
            if (availableExtSet.contains(VK_KHR_RAY_QUERY_EXTENSION_NAME) &&
                availableExtSet.contains(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME) &&
                availableExtSet.contains(VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME) &&
                hasFeatureList(supportedRayQuery, optionalRayQueryFeatures) &&
                supportedAccelStruct.accelerationStructure == VK_TRUE &&
                supportedAccelStruct.descriptorBindingAccelerationStructureUpdateAfterBind == VK_TRUE)
            {
                tempCaps.rayQuery = true;
                tempEnabledExts.push_back(VK_KHR_RAY_QUERY_EXTENSION_NAME);
                tempEnabledExts.push_back(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME);
                tempEnabledExts.push_back(VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME);
                deviceScore += 150;
            }

            VkPhysicalDeviceAccelerationStructurePropertiesKHR accelerationStructureProperties{};
            accelerationStructureProperties.sType =
                VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR;
            VkPhysicalDeviceSubgroupProperties subgroupProps{
                .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_PROPERTIES,
                .pNext = &accelerationStructureProperties
            };
            VkPhysicalDeviceProperties2 props2{
                .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &subgroupProps
            };
            vkGetPhysicalDeviceProperties2(pDevice, &props2);
            tempCaps.subgroupSize = subgroupProps.subgroupSize;
            tempCaps.maxColorAttachments = deviceProps.limits.maxColorAttachments;
            tempCaps.maxPushConstantSize = deviceProps.limits.maxPushConstantsSize;
            tempCaps.maxSamplerAnisotropy = deviceProps.limits.maxSamplerAnisotropy;
            tempCaps.maxBoundDescriptorSets = deviceProps.limits.maxBoundDescriptorSets;
            tempCaps.maxDescriptorSetSampledImages = deviceProps.limits.maxDescriptorSetSampledImages;
            tempCaps.maxDescriptorSetStorageImages = deviceProps.limits.maxDescriptorSetStorageImages;
            tempCaps.maxDescriptorSetAccelerationStructures = accelerationStructureProperties.
                maxDescriptorSetAccelerationStructures;

            VkSurfaceCapabilitiesKHR surfaceCaps = GetPhysicalDeviceSurfaceCaps(pDevice);
            tempCaps.surface = surfaceCaps;

            auto presentModes = GetPhysicalDevicePresentModes(pDevice);
            tempCaps.presentModes = presentModes;

            auto surfaceFormats = GetPhysicalDeviceSurfaceFormats(pDevice);
            tempCaps.surfaceFormats = surfaceFormats;

            if (tempCaps.presentModes.empty() || tempCaps.surfaceFormats.empty())
            {
                continue;
            }

            VkPhysicalDeviceMemoryProperties deviceMemoryProps{};
            vkGetPhysicalDeviceMemoryProperties(pDevice, &deviceMemoryProps);
            for (uint32_t i = 0; i < deviceMemoryProps.memoryHeapCount; ++i)
            {
                deviceScore += static_cast<uint32_t>(deviceMemoryProps.memoryHeaps[i].size / (1024 * 1024 * 64));
            }

            if (deviceScore > maxScore)
            {
                maxScore = deviceScore;
                indices = tempIndices;
                physicalDevice = pDevice;

                physicalDeviceProps = deviceProps;
                memoryProperties = deviceMemoryProps;
                physicalDeviceFeats = supportedFeats2.features;
                capabilities = tempCaps;
                enabledDeviceExtensions = std::move(tempEnabledExts);
            }
        }

        return physicalDevice != VK_NULL_HANDLE;;
    }

    bool Context::CreateLogicalDevice()
    {
        VkPhysicalDeviceFeatures2 deviceFeatures{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
        VkPhysicalDeviceVulkan11Features deviceFeatures11{
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES
        };
        VkPhysicalDeviceVulkan12Features deviceFeatures12{
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES
        };
        VkPhysicalDeviceVulkan13Features deviceFeatures13{
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES
        };

        enableFeatureList(deviceFeatures.features, vulkanFeatures);
        enableFeatureList(deviceFeatures11, vulkanFeatures11);
        enableFeatureList(deviceFeatures12, vulkanFeatures12);
        enableFeatureList(deviceFeatures13, vulkanFeatures13);

        deviceFeatures.pNext = &deviceFeatures11;
        deviceFeatures11.pNext = &deviceFeatures12;
        deviceFeatures12.pNext = &deviceFeatures13;
        void** tailNext = &deviceFeatures13.pNext;

        VkPhysicalDeviceMeshShaderFeaturesEXT meshFeatures{
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MESH_SHADER_FEATURES_EXT
        };
        if (capabilities.meshShaders)
        {
            enableFeatureList(meshFeatures, optionalMeshFeatures);
            *tailNext = &meshFeatures;
            tailNext = &meshFeatures.pNext;
        }

        VkPhysicalDeviceRayQueryFeaturesKHR rayQueryFeatures{
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR
        };
        VkPhysicalDeviceAccelerationStructureFeaturesKHR accelStructFeatures{
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR
        };
        if (capabilities.rayQuery)
        {
            enableFeatureList(rayQueryFeatures, optionalRayQueryFeatures);
            accelStructFeatures.accelerationStructure = VK_TRUE;
            accelStructFeatures.descriptorBindingAccelerationStructureUpdateAfterBind = VK_TRUE;

            *tailNext = &rayQueryFeatures;
            tailNext = &rayQueryFeatures.pNext;
            *tailNext = &accelStructFeatures;
            tailNext = &accelStructFeatures.pNext;
        }

        float priority = 1.0f;
        std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;

        VkDeviceQueueCreateInfo graphicsQueueInfo{.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
        graphicsQueueInfo.queueFamilyIndex = indices.graphicsFamily.value();
        graphicsQueueInfo.queueCount = 1;
        graphicsQueueInfo.pQueuePriorities = &priority;
        queueCreateInfos.push_back(graphicsQueueInfo);

        if (indices.graphicsFamily.value() != indices.presentFamily.value())
        {
            VkDeviceQueueCreateInfo presentQueueInfo{.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
            presentQueueInfo.queueFamilyIndex = indices.presentFamily.value();
            presentQueueInfo.queueCount = 1;
            presentQueueInfo.pQueuePriorities = &priority;
            queueCreateInfos.push_back(presentQueueInfo);
        }

        VkDeviceCreateInfo deviceInfo{.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
        deviceInfo.pNext = &deviceFeatures;
        deviceInfo.pEnabledFeatures = nullptr;
        deviceInfo.enabledExtensionCount = static_cast<uint32_t>(enabledDeviceExtensions.size());
        deviceInfo.ppEnabledExtensionNames = enabledDeviceExtensions.data();
        deviceInfo.queueCreateInfoCount = static_cast<uint32_t>(queueCreateInfos.size());
        deviceInfo.pQueueCreateInfos = queueCreateInfos.data();

        return vkCreateDevice(physicalDevice, &deviceInfo, nullptr, &device) == VK_SUCCESS;
    }

    void Context::CreateQueues()
    {
        VkDeviceQueueInfo2 queueInfo{};
        queueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_INFO_2;
        queueInfo.flags = 0;
        queueInfo.queueFamilyIndex = indices.graphicsFamily.value();;
        queueInfo.queueIndex = 0;
        queueInfo.pNext = nullptr;

        vkGetDeviceQueue2(device, &queueInfo, &graphicsQueue);

        if (indices.graphicsFamily.value() != indices.presentFamily.value())
        {
            queueInfo.queueFamilyIndex = indices.presentFamily.value();;

            vkGetDeviceQueue2(device, &queueInfo, &presentQueue);
        }
        else
        {
            presentQueue = graphicsQueue;
        }
    }

    bool Context::CreateCommandPool()
    {
        VkCommandPoolCreateInfo poolInfo{};
        poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        poolInfo.queueFamilyIndex = indices.graphicsFamily.value();

        if (vkCreateCommandPool(device, &poolInfo, nullptr, &commandPool) != VK_SUCCESS)
        {
            return false;
        }

        return true;
    }

    bool Context::submitImmediate(const std::function<void(VkCommandBuffer)>& recordCallback)
    {
        if (immediateBuffer == VK_NULL_HANDLE)
        {
            VkCommandBufferAllocateInfo allocInfo{};
            allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
            allocInfo.commandPool = commandPool;
            allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
            allocInfo.commandBufferCount = 1;

            if (vkAllocateCommandBuffers(device, &allocInfo, &immediateBuffer) != VK_SUCCESS)
            {
                return false;
            }
        }

        VkCommandBufferBeginInfo beginInfo{};
        beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

        vkBeginCommandBuffer(immediateBuffer, &beginInfo);

        recordCallback(immediateBuffer);

        vkEndCommandBuffer(immediateBuffer);

        VkCommandBufferSubmitInfo cmdSubmitInfo{};
        cmdSubmitInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
        cmdSubmitInfo.commandBuffer = immediateBuffer;

        VkSubmitInfo2 submitInfo{};
        submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
        submitInfo.commandBufferInfoCount = 1;
        submitInfo.pCommandBufferInfos = &cmdSubmitInfo;

        if (immediateFence == VK_NULL_HANDLE)
        {
            VkFenceCreateInfo fenceInfo{};
            fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
            vkCreateFence(device, &fenceInfo, nullptr, &immediateFence);
        }

        if (vkQueueSubmit2(graphicsQueue, 1, &submitInfo, immediateFence) != VK_SUCCESS)
        {
            return false;
        };

        vkWaitForFences(device, 1, &immediateFence, VK_TRUE, UINT64_MAX);
        vkResetFences(device, 1, &immediateFence);

        return true;
    }

    VkPhysicalDeviceProperties Context::GetPhysicalDeviceProps(VkPhysicalDevice pDevice) const
    {
        VkPhysicalDeviceProperties props;
        vkGetPhysicalDeviceProperties(pDevice, &props);
        return props;
    }

    VkSurfaceCapabilitiesKHR Context::GetPhysicalDeviceSurfaceCaps(VkPhysicalDevice pDevice) const
    {
        VkSurfaceCapabilitiesKHR props;
        vkGetPhysicalDeviceSurfaceCapabilitiesKHR(pDevice, surface, &props);
        return props;
    }

    std::unordered_set<VkPresentModeKHR> Context::GetPhysicalDevicePresentModes(VkPhysicalDevice pDevice) const
    {
        uint32_t presentModeCount = 0;
        vkGetPhysicalDeviceSurfacePresentModesKHR(pDevice, surface, &presentModeCount, nullptr);

        std::vector<VkPresentModeKHR> modes(presentModeCount);
        if (presentModeCount > 0)
        {
            vkGetPhysicalDeviceSurfacePresentModesKHR(pDevice, surface, &presentModeCount, modes.data());
        }

        return {modes.begin(), modes.end()};
    }

    std::vector<VkSurfaceFormatKHR> Context::GetPhysicalDeviceSurfaceFormats(VkPhysicalDevice pDevice) const
    {
        uint32_t formatCount = 0;
        vkGetPhysicalDeviceSurfaceFormatsKHR(pDevice, surface, &formatCount, nullptr);

        std::vector<VkSurfaceFormatKHR> formats(formatCount);
        if (formatCount > 0)
        {
            vkGetPhysicalDeviceSurfaceFormatsKHR(pDevice, surface, &formatCount, formats.data());
        }

        return formats;
    }

    void Context::SetObjectName(uint64_t objectHandle, VkObjectType objectType, std::string_view name) const
    {
        if (extFn.pfnSetObjectName && device != VK_NULL_HANDLE && objectHandle != 0)
        {
            std::string nullTerminatedName(name);
            VkDebugUtilsObjectNameInfoEXT info{
                .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT,
                .pNext = nullptr,
                .objectType = objectType,
                .objectHandle = objectHandle,
                .pObjectName = nullTerminatedName.c_str()
            };
            extFn.pfnSetObjectName(device, &info);
        }
    }

    void Context::SetObjectTag(uint64_t objectHandle, VkObjectType objectType, uint64_t tag, size_t tagSize,
                               const void* tagData) const
    {
        if (extFn.pfnSetObjectTag && device != VK_NULL_HANDLE && objectHandle != 0)
        {
            VkDebugUtilsObjectTagInfoEXT info{
                .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_TAG_INFO_EXT,
                .pNext = nullptr,
                .objectType = objectType,
                .objectHandle = objectHandle,
                .tagName = tag,
                .tagSize = tagSize,
                .pTag = tagData
            };
            extFn.pfnSetObjectTag(device, &info);
        }
    }

    void Context::UpdateSurfaceCaps()
    {
        vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice, surface, &capabilities.surface);
    }

    void Context::LoadExtensionFunctions()
    {
        LoadDeviceProc(device, extFn.pfnSetObjectName, "vkSetDebugUtilsObjectNameEXT");
        LoadDeviceProc(device, extFn.pfnSetObjectTag, "vkSetDebugUtilsObjectTagEXT");
        LoadDeviceProc(device, extFn.pfnCmdBeginLabel, "vkCmdBeginDebugUtilsLabelEXT");
        LoadDeviceProc(device, extFn.pfnCmdEndLabel, "vkCmdEndDebugUtilsLabelEXT");
        LoadDeviceProc(device, extFn.pfnCmdInsertLabel, "vkCmdInsertLabelDebugUtilsLabelEXT");
        LoadDeviceProc(device, extFn.pfnQueueBeginLabel, "vkCmdQueueBeginDebugUtilsLabelEXT");
        LoadDeviceProc(device, extFn.pfnQueueEndLabel, "vkQueueEndLabelDebugUtilsLabelEXT");
        LoadDeviceProc(device, extFn.pfnQueueEndLabel, "vkQueueEndLabelDebugUtilsLabelEXT");
        LoadDeviceProc(device, extFn.pfnCmdDrawMeshTasksEXT, "vkCmdDrawMeshTasksEXT");
        LoadDeviceProc(device, extFn.pfnCmdDrawMeshTasksIndirectEXT, "vkCmdDrawMeshTasksIndirectEXT");
        LoadDeviceProc(device, extFn.pfnCmdDrawMeshTasksIndirectCountEXT, "vkCmdDrawMeshTasksIndirectCountEXT");
        LoadDeviceProc(device, extFn.pfnGetCalibratedTimestampsEXT, "vkGetCalibratedTimestampsEXT");
    }
}