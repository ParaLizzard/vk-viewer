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
#include <span>
#include <string_view>
#include <unordered_set>
#include <vector>
#include "../core/Window.h"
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
        uint32_t maxColorAttachments = 8;
        uint32_t maxPushConstantSize = 128;
        float maxSamplerAnisotropy = 1.f;
        uint32_t maxBoundDescriptorSets = 64;
        uint32_t maxDescriptorSetSampledImages = 512;
        uint32_t maxDescriptorSetStorageImages = 512;
        uint32_t maxDescriptorSetAccelerationStructures = 512;
        VkSurfaceCapabilitiesKHR surface{};
        std::unordered_set<VkPresentModeKHR> presentModes{};
        std::vector<VkSurfaceFormatKHR> surfaceFormats{};
    };

    /**
     * @brief Type used to list enabled physical device features
     */
    template <typename FeatureStruct>
    using FeatureList = std::span<VkBool32 FeatureStruct::* const>;

    /**
     *  @brief Maps a Vulkan handle type to its corresponding VkObjectType enumerator.
     */
    template<typename T>
    struct VulkanObjectTypeTraits;

    /**
    * @brief Defines explicit VulkanObjectTypeTraits specialization for a Vulkan handle type.
    */
    #define DEFINE_VK_OBJECT_TYPE_TRAIT(Type, EnumValue) \
            template<> struct VulkanObjectTypeTraits<Type> { \
                static constexpr VkObjectType value = EnumValue; \
            };

        DEFINE_VK_OBJECT_TYPE_TRAIT(VkInstance, VK_OBJECT_TYPE_INSTANCE)
        DEFINE_VK_OBJECT_TYPE_TRAIT(VkPhysicalDevice, VK_OBJECT_TYPE_PHYSICAL_DEVICE)
        DEFINE_VK_OBJECT_TYPE_TRAIT(VkDevice, VK_OBJECT_TYPE_DEVICE)
        DEFINE_VK_OBJECT_TYPE_TRAIT(VkQueue, VK_OBJECT_TYPE_QUEUE)
        DEFINE_VK_OBJECT_TYPE_TRAIT(VkSemaphore, VK_OBJECT_TYPE_SEMAPHORE)
        DEFINE_VK_OBJECT_TYPE_TRAIT(VkCommandBuffer, VK_OBJECT_TYPE_COMMAND_BUFFER)
        DEFINE_VK_OBJECT_TYPE_TRAIT(VkFence, VK_OBJECT_TYPE_FENCE)
        DEFINE_VK_OBJECT_TYPE_TRAIT(VkDeviceMemory, VK_OBJECT_TYPE_DEVICE_MEMORY)
        DEFINE_VK_OBJECT_TYPE_TRAIT(VkBuffer, VK_OBJECT_TYPE_BUFFER)
        DEFINE_VK_OBJECT_TYPE_TRAIT(VkImage, VK_OBJECT_TYPE_IMAGE)
        DEFINE_VK_OBJECT_TYPE_TRAIT(VkEvent, VK_OBJECT_TYPE_EVENT)
        DEFINE_VK_OBJECT_TYPE_TRAIT(VkQueryPool, VK_OBJECT_TYPE_QUERY_POOL)
        DEFINE_VK_OBJECT_TYPE_TRAIT(VkBufferView, VK_OBJECT_TYPE_BUFFER_VIEW)
        DEFINE_VK_OBJECT_TYPE_TRAIT(VkImageView, VK_OBJECT_TYPE_IMAGE_VIEW)
        DEFINE_VK_OBJECT_TYPE_TRAIT(VkShaderModule, VK_OBJECT_TYPE_SHADER_MODULE)
        DEFINE_VK_OBJECT_TYPE_TRAIT(VkPipelineCache, VK_OBJECT_TYPE_PIPELINE_CACHE)
        DEFINE_VK_OBJECT_TYPE_TRAIT(VkPipelineLayout, VK_OBJECT_TYPE_PIPELINE_LAYOUT)
        DEFINE_VK_OBJECT_TYPE_TRAIT(VkPipeline, VK_OBJECT_TYPE_PIPELINE)
        DEFINE_VK_OBJECT_TYPE_TRAIT(VkDescriptorSetLayout, VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT)
        DEFINE_VK_OBJECT_TYPE_TRAIT(VkSampler, VK_OBJECT_TYPE_SAMPLER)
        DEFINE_VK_OBJECT_TYPE_TRAIT(VkDescriptorPool, VK_OBJECT_TYPE_DESCRIPTOR_POOL)
        DEFINE_VK_OBJECT_TYPE_TRAIT(VkDescriptorSet, VK_OBJECT_TYPE_DESCRIPTOR_SET)
        DEFINE_VK_OBJECT_TYPE_TRAIT(VkCommandPool, VK_OBJECT_TYPE_COMMAND_POOL)
        DEFINE_VK_OBJECT_TYPE_TRAIT(VkSurfaceKHR, VK_OBJECT_TYPE_SURFACE_KHR)
        DEFINE_VK_OBJECT_TYPE_TRAIT(VkSwapchainKHR, VK_OBJECT_TYPE_SWAPCHAIN_KHR)

    #undef DEFINE_VK_OBJECT_TYPE_TRAIT

    /**
     * @brief Struct used to store vulkan extension functions, which are dynamically loaded
     */
    struct ExtensionFunctions {
            PFN_vkCreateDebugUtilsMessengerEXT pfnCreateDebugMessenger = nullptr;
            PFN_vkDestroyDebugUtilsMessengerEXT pfnDestroyDebugMessenger = nullptr;
            PFN_vkSetDebugUtilsObjectNameEXT pfnSetObjectName = nullptr;
            PFN_vkSetDebugUtilsObjectTagEXT pfnSetObjectTag = nullptr;
            PFN_vkCmdBeginDebugUtilsLabelEXT pfnCmdBeginLabel = nullptr;
            PFN_vkCmdEndDebugUtilsLabelEXT pfnCmdEndLabel = nullptr;
            PFN_vkCmdInsertDebugUtilsLabelEXT pfnCmdInsertLabel = nullptr;
            PFN_vkQueueBeginDebugUtilsLabelEXT pfnQueueBeginLabel = nullptr;
            PFN_vkQueueEndDebugUtilsLabelEXT pfnQueueEndLabel = nullptr;
            PFN_vkCmdDrawMeshTasksEXT pfnCmdDrawMeshTasksEXT = nullptr;
            PFN_vkCmdDrawMeshTasksIndirectEXT pfnCmdDrawMeshTasksIndirectEXT = nullptr;
            PFN_vkCmdDrawMeshTasksIndirectCountEXT pfnCmdDrawMeshTasksIndirectCountEXT = nullptr;
            PFN_vkGetCalibratedTimestampsEXT pfnGetCalibratedTimestampsEXT = nullptr;
        };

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

        /**
         *  @brief Sets name for a Vulkan object for debugging
         *
         *  @param objectHandle Any handle of the Vulkan object you wish to name
         *  @param objectType Vulkan object type enum
         *  @param name Name you wish to give to the Vulkan object
         */
        void SetObjectName(uint64_t objectHandle, VkObjectType objectType, std::string_view name) const;


        /**
         *  @brief Sets name for a Vulkan object with deduced ObjectType for debugging
         *
         *  @param handle Any handle of the Vulkan object you wish to name
         *  @param name Name you wish to give to the Vulkan object
         */
        template<typename T>
        void SetObjectName(T handle, std::string_view name) const
        {
            SetObjectName(reinterpret_cast<uint64_t>(handle), VulkanObjectTypeTraits<T>::value, name);
        }

        /**
         *  @brief Associates arbitrary debug tag data with a Vulkan object.
         *
         *  @param objectHandle Any handle of the Vulkan object you wish to give a tag
         *  @param objectType Vulkan object type enum
         *  @param tag Application-defined tag identifier or name
         *  @param tagSize Size of tagData in bytes.
         *  @param tagData Pointer to the raw tag data buffer
         */
        void SetObjectTag(uint64_t objectHandle,
                          VkObjectType objectType,
                          uint64_t tag,
                          size_t tagSize,
                          const void *tagData) const;

        void UpdateSurfaceCaps();

        // Getters
        VkDevice& Device() { return device; }
        VkInstance& Instance() { return instance; }
        VkPhysicalDevice& PhysicalDevice() { return physicalDevice; }
        VkCommandPool& CommandPool() { return commandPool; }
        VmaAllocator& Allocator() { return allocator; }
        VkQueue& GetGraphicsQueue() {return graphicsQueue;}
        VkQueue& GetPresentQueue() {return presentQueue;}
        VkSurfaceKHR& GetSurface() { return surface; }
        ExtensionFunctions& GetExtensionFunctions() { return extFn; }
        QueueFamilyIndices GetIndices() const {return indices;}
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
        void LoadExtensionFunctions();

        VkPhysicalDeviceProperties GetPhysicalDeviceProps(VkPhysicalDevice physicalDevice) const;
        VkSurfaceCapabilitiesKHR GetPhysicalDeviceSurfaceCaps(VkPhysicalDevice pDevice) const;
        std::unordered_set<VkPresentModeKHR> GetPhysicalDevicePresentModes(VkPhysicalDevice pDevice) const;
        std::vector<VkSurfaceFormatKHR> GetPhysicalDeviceSurfaceFormats(VkPhysicalDevice pDevice) const;

        template <typename FnPtr>
        void LoadInstanceProc(VkInstance instance, FnPtr& outFn, const char* name)
        {
            outFn = reinterpret_cast<FnPtr>(vkGetInstanceProcAddr(instance, name));
        }

        template <typename FnPtr>
        void LoadDeviceProc(VkDevice device, FnPtr& outFn, const char* name)
        {
            outFn = reinterpret_cast<FnPtr>(vkGetDeviceProcAddr(device, name));
        }

        template <typename FeatureStruct>
        bool hasFeatureList(const FeatureStruct& supported, std::type_identity_t<FeatureList<FeatureStruct>> required);

        template <typename FeatureStruct>
        void enableFeatureList(FeatureStruct& featureList, std::type_identity_t<FeatureList<FeatureStruct>> enable);

        // Required physical device extensions
        const std::vector<const char*> requiredExtensions = {
            VK_KHR_SWAPCHAIN_EXTENSION_NAME,
            VK_EXT_MEMORY_BUDGET_EXTENSION_NAME,
        };

        /*
         *  Enabled physical device features
         */

        // Required physical device features
        static constexpr std::array vulkanFeatures{
            &VkPhysicalDeviceFeatures::samplerAnisotropy,
            &VkPhysicalDeviceFeatures::shaderStorageImageReadWithoutFormat,
            &VkPhysicalDeviceFeatures::shaderStorageImageWriteWithoutFormat,
        };

        static constexpr std::array vulkanFeatures11{
            &VkPhysicalDeviceVulkan11Features::multiview,
            &VkPhysicalDeviceVulkan11Features::shaderDrawParameters,
        };

        static constexpr std::array vulkanFeatures12{
            &VkPhysicalDeviceVulkan12Features::bufferDeviceAddress,
            &VkPhysicalDeviceVulkan12Features::descriptorBindingPartiallyBound,
            &VkPhysicalDeviceVulkan12Features::descriptorBindingSampledImageUpdateAfterBind,
            &VkPhysicalDeviceVulkan12Features::descriptorBindingStorageImageUpdateAfterBind,
            &VkPhysicalDeviceVulkan12Features::shaderSampledImageArrayNonUniformIndexing,
            &VkPhysicalDeviceVulkan12Features::shaderStorageImageArrayNonUniformIndexing,
            &VkPhysicalDeviceVulkan12Features::runtimeDescriptorArray,
            &VkPhysicalDeviceVulkan12Features::descriptorBindingUpdateUnusedWhilePending ,
        };

        static constexpr std::array vulkanFeatures13{
            &VkPhysicalDeviceVulkan13Features::dynamicRendering,
            &VkPhysicalDeviceVulkan13Features::maintenance4,
            &VkPhysicalDeviceVulkan13Features::synchronization2,
        };

        // Optional physical device features (enabled if supported)
        static constexpr std::array optionalMeshFeatures{
            &VkPhysicalDeviceMeshShaderFeaturesEXT::taskShader,
            &VkPhysicalDeviceMeshShaderFeaturesEXT::meshShader,
        };

        static constexpr std::array optionalRayQueryFeatures{
            &VkPhysicalDeviceRayQueryFeaturesKHR::rayQuery,
        };

        ExtensionFunctions extFn{};
        DeviceCapabilities capabilities{};
        std::vector<const char*> enabledDeviceExtensions;

        QueueFamilyIndices indices;
        std::vector<VkPhysicalDevice> physicalDevices;
        VkPhysicalDeviceProperties physicalDeviceProps{};
        VkPhysicalDeviceFeatures physicalDeviceFeats{};
        VkPhysicalDeviceMemoryProperties memoryProperties{};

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
