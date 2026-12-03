// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// Context.h
// Owns vulkan context including instance, device, queues, VMA allocator

#pragma once

#include <functional>
#include <optional>
#include <vulkan/vulkan.h>
#include <initializer_list>
#include <vector>
#include "Window.h"
#include <vma/vk_mem_alloc.h>



namespace vkvw
{
    struct QueueFamilyIndices {
        std::optional<uint32_t> graphicsFamily;
        std::optional<uint32_t> presentFamily;

        bool isComplete() const {
            return graphicsFamily.has_value() && presentFamily.has_value();
        }
    };

    /**
     * @brief Hardware capabilities queried during physical device selection and enabled on the logical device
     */
    struct DeviceCapabilities {
        bool meshShaders = false;
        bool rayQuery = false;
        bool descriptorBuffer = false;
        uint32_t subgroupSize = 32;
    };

    template <typename FeatureStruct>
    using FeatureList = std::initializer_list<VkBool32 FeatureStruct::*>;

    class Context
    {
    public:
        Context() = default;
        ~Context();

        // Non-copyable, non-movable
        Context(const Context&) = delete;
        Context& operator=(const Context&) = delete;
        Context(Context&&) noexcept = delete;
        Context& operator=(Context&&) noexcept = delete;

        /**
         * @brief Bootstraps the entire Vulkan interface and
         *
         * @param window   Window abstraction for creating surface and getting instance requirements
         * @param enableValidation  Whether to enable Khronos validation layers and debug messenger logging
         * @return  True, if every part of Vulkan environment was successfully initialized
         */
        bool Init(Window& window, bool enableValidation);

        /**
        * @brief Allocates command buffer, records synchronous work and immediately submits it
        * @note Blocks CPU via vkWaitForFences and its intended for one-off resource uploads/initialization
        *
        * @param recordCallback  callback with commands to submit
        * @return If all operations resulted with success
        */
        bool submitImmediate(const std::function<void(VkCommandBuffer)>& recordCallback);

        // Getters
        VkDevice& Device() { return device; }
        VkInstance& Instance() { return instance; }
        VkPhysicalDevice& PhysicalDevice() { return physicalDevice; }
        VkCommandPool& CommandPool() { return commandPool; }
        VmaAllocator& Allocator() { return allocator; }
        VkQueue& GetGraphicsQueue() {return graphicsQueue;}
        VkQueue& GetPresentQueue() {return presentQueue;}
        VkSurfaceKHR& GetSurface() { return surface; }
        const DeviceCapabilities& GetCapabilities() const { return capabilities; }
        uint32_t GetMinimalApiVersion() const { return VK_API_VERSION_1_3; }

    private:
        bool CreateAllocator();
        bool CreateInstance(Window& window, bool enableValidation);
        bool CreatePhysicalDevice();
        bool CreateLogicalDevice();
        void CreateQueues();
        bool CreateCommandPool();
        bool CreateDebugMessenger();

        VkPhysicalDeviceProperties GetPhysicalDeviceProps(VkPhysicalDevice physicalDevice) const;

        QueueFamilyIndices indices;
        DeviceCapabilities capabilities{};
        std::vector<const char*> enabledDeviceExtensions;

        std::vector<VkPhysicalDevice> physicalDevices;
        VkPhysicalDeviceProperties physicalDeviceProps{};
        VkPhysicalDeviceFeatures physicalDeviceFeats{};
        VkPhysicalDeviceMemoryProperties memoryProperties{};

        // Required physical device extensions
        const std::vector<const char*> requiredExtensions = {
            VK_KHR_SWAPCHAIN_EXTENSION_NAME,
            VK_EXT_MEMORY_BUDGET_EXTENSION_NAME,
        };

        template <typename FeatureStruct>
        bool hasFeatureList(const FeatureStruct& supported, FeatureList<FeatureStruct> required);

        template <typename FeatureStruct>
        void enableFeatureList(FeatureStruct& featureList, FeatureList<FeatureStruct> enable);

        /*
         *  Enabled physical device features
         */

        // Required physical device features
        FeatureList<VkPhysicalDeviceFeatures> vulkanFeatures{
            &VkPhysicalDeviceFeatures::samplerAnisotropy,
        };

        FeatureList<VkPhysicalDeviceVulkan11Features> vulkanFeatures11{};

        FeatureList<VkPhysicalDeviceVulkan12Features> vulkanFeatures12{
            &VkPhysicalDeviceVulkan12Features::bufferDeviceAddress,
            &VkPhysicalDeviceVulkan12Features::descriptorBindingPartiallyBound,
        };

        FeatureList<VkPhysicalDeviceVulkan13Features> vulkanFeatures13{
            &VkPhysicalDeviceVulkan13Features::dynamicRendering,
            &VkPhysicalDeviceVulkan13Features::maintenance4,
            &VkPhysicalDeviceVulkan13Features::synchronization2,
        };

        // Optional physical device features (enabled if supported)
        FeatureList<VkPhysicalDeviceMeshShaderFeaturesEXT> optionalMeshFeatures{
            &VkPhysicalDeviceMeshShaderFeaturesEXT::taskShader,
            &VkPhysicalDeviceMeshShaderFeaturesEXT::meshShader,
        };

        FeatureList<VkPhysicalDeviceRayQueryFeaturesKHR> optionalRayQueryFeatures{
            &VkPhysicalDeviceRayQueryFeaturesKHR::rayQuery,
        };

        // Instances
        VkInstance instance = VK_NULL_HANDLE;
        VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
        VkDevice device = VK_NULL_HANDLE;
        VkSurfaceKHR surface = VK_NULL_HANDLE;
        VkCommandPool commandPool = VK_NULL_HANDLE;
        VmaAllocator allocator = VK_NULL_HANDLE;
        VkQueue graphicsQueue = VK_NULL_HANDLE;
        VkQueue presentQueue = VK_NULL_HANDLE;
        VkDebugUtilsMessengerEXT debugMessenger = VK_NULL_HANDLE;
        VkCommandBuffer immediateBuffer = VK_NULL_HANDLE;
        VkFence immediateFence = VK_NULL_HANDLE;
    };
}
