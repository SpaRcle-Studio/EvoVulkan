//
// Created by Nikita on 05.05.2021.
//

#include <EvoVulkan/Tools/VulkanTools.h>

namespace EvoVulkan::Tools {
    namespace Details {
        struct ImageLayoutTransition {
            VkImageLayout oldLayout;
            VkImageLayout newLayout;
            VkAccessFlags srcAccess;
            VkAccessFlags dstAccess;
            VkPipelineStageFlags srcStage;
            VkPipelineStageFlags dstStage;
        };

        static constexpr std::array ImageLayoutTransitions = {
            ImageLayoutTransition {
                VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                0, VK_ACCESS_TRANSFER_WRITE_BIT,
                VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT
            },
            ImageLayoutTransition {
                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                VK_ACCESS_SHADER_READ_BIT, VK_ACCESS_TRANSFER_READ_BIT,
                VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT
            },
            ImageLayoutTransition {
                VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
                VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT
            },
            ImageLayoutTransition {
                VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                VK_ACCESS_TRANSFER_READ_BIT, VK_ACCESS_SHADER_READ_BIT,
                VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT
            },
            ImageLayoutTransition {
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
                VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT
            },
            ImageLayoutTransition {
                VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
                0, VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT
            },
            ImageLayoutTransition {
                VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL,
                VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
                VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT
            },
            ImageLayoutTransition {
                VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                0, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT
            },
            ImageLayoutTransition {
                VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_OPTIMAL,
                0, VK_ACCESS_SHADER_READ_BIT,
                VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT
            },
            ImageLayoutTransition {
                VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
                VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT
            },
            ImageLayoutTransition {
                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                VK_ACCESS_SHADER_READ_BIT, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT
            }
        };

        struct TexelBlock {
            uint32_t width = 1;
            uint32_t height = 1;
            uint32_t bytes = 4;
        };

        static TexelBlock GetTexelBlock(VkFormat format) {
            if (!IsBlockCompressedFormat(format)) {
                return { 1, 1, format == VK_FORMAT_R16G16B16A16_SFLOAT ? 8u : 4u };
            }

            switch (format) {
                case VK_FORMAT_BC1_RGB_UNORM_BLOCK:
                case VK_FORMAT_BC1_RGB_SRGB_BLOCK:
                case VK_FORMAT_BC1_RGBA_UNORM_BLOCK:
                case VK_FORMAT_BC1_RGBA_SRGB_BLOCK:
                case VK_FORMAT_BC4_UNORM_BLOCK:
                case VK_FORMAT_BC4_SNORM_BLOCK:
                case VK_FORMAT_ETC2_R8G8B8_UNORM_BLOCK:
                case VK_FORMAT_ETC2_R8G8B8_SRGB_BLOCK:
                case VK_FORMAT_ETC2_R8G8B8A1_UNORM_BLOCK:
                case VK_FORMAT_ETC2_R8G8B8A1_SRGB_BLOCK:
                case VK_FORMAT_EAC_R11_UNORM_BLOCK:
                case VK_FORMAT_EAC_R11_SNORM_BLOCK:
                    return { 4, 4, 8 };
                case VK_FORMAT_ASTC_6x6_UNORM_BLOCK:
                case VK_FORMAT_ASTC_6x6_SRGB_BLOCK:
                    return { 6, 6, 16 };
                case VK_FORMAT_ASTC_8x8_UNORM_BLOCK:
                case VK_FORMAT_ASTC_8x8_SRGB_BLOCK:
                    return { 8, 8, 16 };
                default:
                    return { 4, 4, 16 };
            }
        }
    }

    VkShaderModule LoadShaderModule(const SR_UTILS_NS::Vector<uint32_t>& spirV, VkDevice device) {
        if (spirV.empty()) {
            VK_ERROR("Tools::LoadShaderModule() : spirV is empty!");
            return VK_NULL_HANDLE;
        }

        VkShaderModuleCreateInfo createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        createInfo.codeSize = spirV.size() * sizeof(uint32_t);
        createInfo.pCode = spirV.data();

        VkShaderModule shaderModule = VK_NULL_HANDLE;
        if (vkCreateShaderModule(device, &createInfo, nullptr, &shaderModule) != VK_SUCCESS) {
            VK_ERROR("Tools::LoadShaderModule() : failed to create vulkan shader module from spirV!");
            return VK_NULL_HANDLE;
        }

        return shaderModule;
    }

    VkPipelineLayout CreatePipelineLayout(const VkDevice& device, uint32_t setLayoutCount, VkDescriptorSetLayout descriptorSetLayout, const SR_UTILS_NS::Vector<VkPushConstantRange>& pushConstants) {
        EVK_TRACY_ZONE;

        for (auto&& pushConstant : pushConstants) {
            if (pushConstant.stageFlags == 0) {
                VK_ERROR("Tools::CreatePipelineLayout() : push constant does not contains any stages!");
                return VK_NULL_HANDLE;
            }
        }

        const VkPipelineLayoutCreateInfo pipelineLayoutCreateInfo = Initializers::PipelineLayoutCreateInfo(&descriptorSetLayout, setLayoutCount, pushConstants);

        VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
        if (vkCreatePipelineLayout(device, &pipelineLayoutCreateInfo, nullptr, &pipelineLayout) != VK_SUCCESS) {
            VK_ERROR("Tools::CreatePipelineLayout() : failed to create pipeline layout!");
            return VK_NULL_HANDLE;
        }

        return pipelineLayout;
    }

    VkDescriptorSetLayout CreateDescriptorLayout(const VkDevice& device, const SR_UTILS_NS::Vector<VkDescriptorSetLayoutBinding>& setLayoutBindings) {
        EVK_TRACY_ZONE;

        const auto descriptorSetLayoutCreateInfo = Initializers::DescriptorSetLayoutCreateInfo(
            setLayoutBindings.data(),
            static_cast<uint32_t>(setLayoutBindings.size())
        );

        VkDescriptorSetLayout descriptorSetLayout = VK_NULL_HANDLE;
        if (vkCreateDescriptorSetLayout(device, &descriptorSetLayoutCreateInfo, nullptr, &descriptorSetLayout) != VK_SUCCESS) {
            VK_ERROR("Tools::CreateDescriptorLayout() : failed to create descriptor set layout!");
            return VK_NULL_HANDLE;
        }

        return descriptorSetLayout;
    }

    uint8_t GetPixelTypeSize(VkFormat format) {
        if (format == VK_FORMAT_B10G11R11_UFLOAT_PACK32) {
            return sizeof(float_t);
        }
        if (format >= VK_FORMAT_R8_UNORM && format <= VK_FORMAT_B8G8R8A8_SRGB) {
            return sizeof(int8_t);
        }
        if (format >= VK_FORMAT_R16_UNORM && format <= VK_FORMAT_R16G16B16A16_SFLOAT) {
            return sizeof(int16_t);
        }
        if (format >= VK_FORMAT_R32_UINT && format <= VK_FORMAT_R32G32B32A32_SFLOAT) {
            return sizeof(int32_t);
        }
        if (format >= VK_FORMAT_R64_UINT && format <= VK_FORMAT_R64G64B64A64_SFLOAT) {
            return sizeof(int64_t);
        }

        VK_HALT("Tools::GetPixelTypeSize() : unknown format!");
        return 0;
    }

    uint8_t GetPixelChannelsCount(VkFormat format) {
        if (format == VK_FORMAT_B10G11R11_UFLOAT_PACK32) {
            return 3;
        }
        if (format >= VK_FORMAT_R8_UNORM && format <= VK_FORMAT_R8_SRGB) {
            return 1;
        }
        if (format >= VK_FORMAT_R8G8_UNORM && format <= VK_FORMAT_R8G8_SRGB) {
            return 2;
        }
        if (format >= VK_FORMAT_R8G8B8_UNORM && format <= VK_FORMAT_B8G8R8_SRGB) {
            return 3;
        }
        if (format >= VK_FORMAT_R8G8B8A8_UNORM && format <= VK_FORMAT_B8G8R8A8_SRGB) {
            return 4;
        }

        /// sixteen, thirty-two and sixty-four bit formats go in the order R, RG, RGB, RGBA
        if (format >= VK_FORMAT_R16_UNORM && format <= VK_FORMAT_R16G16B16A16_SFLOAT) {
            return static_cast<uint8_t>((format - VK_FORMAT_R16_UNORM) / (VK_FORMAT_R16G16_UNORM - VK_FORMAT_R16_UNORM) + 1);
        }
        if (format >= VK_FORMAT_R32_UINT && format <= VK_FORMAT_R32G32B32A32_SFLOAT) {
            return static_cast<uint8_t>((format - VK_FORMAT_R32_UINT) / (VK_FORMAT_R32G32_UINT - VK_FORMAT_R32_UINT) + 1);
        }
        if (format >= VK_FORMAT_R64_UINT && format <= VK_FORMAT_R64G64B64A64_SFLOAT) {
            return static_cast<uint8_t>((format - VK_FORMAT_R64_UINT) / (VK_FORMAT_R64G64_UINT - VK_FORMAT_R64_UINT) + 1);
        }

        VK_HALT("Tools::GetPixelChannelsCount() : unknown format!");
        return 0;
    }

    bool IsBlockCompressedFormat(VkFormat format) {
        return (format >= VK_FORMAT_BC1_RGB_UNORM_BLOCK && format <= VK_FORMAT_BC7_SRGB_BLOCK) ||
               (format >= VK_FORMAT_ETC2_R8G8B8_UNORM_BLOCK && format <= VK_FORMAT_ASTC_12x12_SRGB_BLOCK);
    }

    VkImageAspectFlags GetDepthFormatAspect(VkFormat format) {
        switch (format) {
            case VK_FORMAT_D16_UNORM_S8_UINT:
            case VK_FORMAT_D24_UNORM_S8_UINT:
            case VK_FORMAT_D32_SFLOAT_S8_UINT:
                return VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;
            case VK_FORMAT_S8_UINT:
                return VK_IMAGE_ASPECT_STENCIL_BIT;
            default:
                return VK_IMAGE_ASPECT_DEPTH_BIT;
        }
    }

    uint32_t GetMaxMipLevels(uint32_t size) {
        uint32_t levels = 1;
        while (size > 1) {
            size >>= 1;
            ++levels;
        }
        return levels;
    }

    VkCommandBuffer AllocateCommandBuffer(const VkDevice& device, VkCommandBufferAllocateInfo allocInfo) {
        if (allocInfo.commandBufferCount != 1) {
            VK_ERROR("Tools::AllocateCommandBuffer() : command buffer count is not 1!");
            return VK_NULL_HANDLE;
        }

        VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
        if (vkAllocateCommandBuffers(device, &allocInfo, &commandBuffer) != VK_SUCCESS) {
            VK_ERROR("Tools::AllocateCommandBuffer() : failed to allocate vulkan command buffer!");
            return VK_NULL_HANDLE;
        }

        return commandBuffer;
    }

    void FreeCommandBuffer(const VkDevice& device, const VkCommandPool& cmdPool, VkCommandBuffer* pCommandBuffer) {
        if (!pCommandBuffer || !*pCommandBuffer) {
            VK_ERROR("Tools::FreeCommandBuffer() : command buffer is nullptr!");
            return;
        }

        vkFreeCommandBuffers(device, cmdPool, 1, pCommandBuffer);
        *pCommandBuffer = VK_NULL_HANDLE;
    }

    VkPipelineCache CreatePipelineCache(const VkDevice& device) {
        VkPipelineCacheCreateInfo pipelineCacheCreateInfo = {};
        pipelineCacheCreateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO;

        VkPipelineCache pipelineCache = VK_NULL_HANDLE;
        const VkResult result = vkCreatePipelineCache(device, &pipelineCacheCreateInfo, nullptr, &pipelineCache);
        if (result != VK_SUCCESS) {
            VK_ERROR("Tools::CreatePipelineCache() : failed to create pipeline cache! Reason: {}", Convert::result_to_description(result));
            return VK_NULL_HANDLE;
        }

        return pipelineCache;
    }

    void DestroyPipelineCache(const VkDevice& device, VkPipelineCache* pCache) {
        if (!pCache || *pCache == VK_NULL_HANDLE) {
            VK_ERROR("Tools::DestroyPipelineCache() : cache is nullptr!");
            return;
        }

        vkDestroyPipelineCache(device, *pCache, nullptr);
        *pCache = VK_NULL_HANDLE;
    }

    VkSemaphore CreateVulkanSemaphore(const VkDevice& device) {
        const VkSemaphoreCreateInfo semaphoreCreateInfo = Initializers::SemaphoreCreateInfo();

        VkSemaphore semaphore = VK_NULL_HANDLE;
        if (vkCreateSemaphore(device, &semaphoreCreateInfo, nullptr, &semaphore) != VK_SUCCESS) {
            VK_ERROR("Tools::CreateVulkanSemaphore() : failed to create vulkan semaphore!");
            return VK_NULL_HANDLE;
        }

        return semaphore;
    }

    void DestroyVulkanSemaphore(const VkDevice& device, VkSemaphore* pSemaphore) {
        if (pSemaphore && *pSemaphore != VK_NULL_HANDLE) {
            vkDestroySemaphore(device, *pSemaphore, nullptr);
            *pSemaphore = VK_NULL_HANDLE;
        }
    }

    VkFence CreateVulkanFence(const VkDevice& device, VkFenceCreateFlags flags) {
        const VkFenceCreateInfo fenceCreateInfo = Initializers::FenceCreateInfo(flags);

        VkFence fence = VK_NULL_HANDLE;
        if (vkCreateFence(device, &fenceCreateInfo, nullptr, &fence) != VK_SUCCESS) {
            VK_ERROR("Tools::CreateVulkanFence() : failed to create vulkan fence!");
            return VK_NULL_HANDLE;
        }

        return fence;
    }

    void DestroyVulkanFence(const VkDevice& device, VkFence* pFence) {
        if (pFence && *pFence != VK_NULL_HANDLE) {
            vkDestroyFence(device, *pFence, nullptr);
            *pFence = VK_NULL_HANDLE;
        }
    }

    VkDebugUtilsMessengerEXT SetupDebugMessenger(const VkInstance& instance) {
        EVK_TRACY_ZONE;
        VK_GRAPH("Tools::SetupDebugMessenger() : setting up vulkan debug messenger...");

        const auto pCreateFunction = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(vkGetInstanceProcAddr(instance, "vkCreateDebugUtilsMessengerEXT"));
        if (!pCreateFunction) {
            VK_ERROR("Tools::SetupDebugMessenger() : debug utils extension is not present!");
            return VK_NULL_HANDLE;
        }

        VkDebugUtilsMessengerCreateInfoEXT createInfo = {};
        Tools::PopulateDebugMessengerCreateInfo(createInfo);

        VkDebugUtilsMessengerEXT debugMessenger = VK_NULL_HANDLE;
        const VkResult result = pCreateFunction(instance, &createInfo, nullptr, &debugMessenger);
        if (result != VK_SUCCESS) {
            VK_ERROR("Tools::SetupDebugMessenger() : failed to set up debug messenger! Reason: {}", Convert::result_to_description(result));
            return VK_NULL_HANDLE;
        }

        return debugMessenger;
    }

    VkDevice CreateLogicalDevice(
        VkPhysicalDevice physicalDevice,
        const Types::FamilyQueues* pQueues,
        const SR_UTILS_NS::Vector<const char*>& extensions,
        const SR_UTILS_NS::Vector<const char*>& validationLayers,
        bool dynamicRendering,
        bool shaderViewportIndexLayerSupported,
        bool deviceFaultSupported
    ) {
        VK_GRAPH("Tools::CreateLogicalDevice() : creating vulkan logical device...");

        const float_t priority = 0.0f;

        SR_UTILS_NS::Vector<VkDeviceQueueCreateInfo> queueCreateInfos;

        for (const int32_t familyIndex : { pQueues->GetGraphicsIndex(), pQueues->GetComputeIndex(), pQueues->GetTransferIndex(), pQueues->GetPresentIndex() }) {
            if (familyIndex < 0) {
                continue;
            }

            bool isAdded = false;
            for (auto&& queueCreateInfo : queueCreateInfos) {
                isAdded |= queueCreateInfo.queueFamilyIndex == static_cast<uint32_t>(familyIndex);
            }
            if (isAdded) {
                continue;
            }

            VkDeviceQueueCreateInfo queueCreateInfo = {};
            queueCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
            queueCreateInfo.queueFamilyIndex = static_cast<uint32_t>(familyIndex);
            queueCreateInfo.queueCount = 1;
            queueCreateInfo.pQueuePriorities = &priority;
            queueCreateInfos.push_back(queueCreateInfo);

            VK_LOG("Tools::CreateLogicalDevice() : queue family index = {}", familyIndex);
        }

        /// Возможности компьют-шейдеров сторонних библиотек включаются только поддерживаемые: pipeline с ними
        /// на устройстве без них - неопределённое поведение
        const auto supportedExtensions = GetSupportedDeviceExtensions(physicalDevice);
        SR_UTILS_NS::Vector<const char*> enabledExtensions = extensions;

        VkPhysicalDeviceSubgroupSizeControlFeaturesEXT subgroupSizeControlFeatures = {};
        subgroupSizeControlFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_SIZE_CONTROL_FEATURES_EXT;
        VkPhysicalDeviceCooperativeMatrixFeaturesKHR cooperativeMatrixFeatures = {};
        cooperativeMatrixFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COOPERATIVE_MATRIX_FEATURES_KHR;
        /// Заголовки Vulkan не всех SDK (Android NDK) знают это расширение
    #ifdef VK_EXT_shader_float8
        VkPhysicalDeviceShaderFloat8FeaturesEXT shaderFloat8Features = {};
        shaderFloat8Features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_FLOAT8_FEATURES_EXT;
    #endif

        void* pOptionalFeatures = nullptr;
        auto&& addOptionalExtension = [&](const char* pName, auto& features) {
            if (!IsExtensionSupported(supportedExtensions, pName)) {
                return;
            }
            bool isEnabled = false;
            for (auto&& pExtension : enabledExtensions) {
                isEnabled |= strcmp(pExtension, pName) == 0;
            }
            if (!isEnabled) {
                enabledExtensions.emplace_back(pName);
            }
            features.pNext = pOptionalFeatures;
            pOptionalFeatures = &features;
        };
        addOptionalExtension(VK_EXT_SUBGROUP_SIZE_CONTROL_EXTENSION_NAME, subgroupSizeControlFeatures);
        addOptionalExtension(VK_KHR_COOPERATIVE_MATRIX_EXTENSION_NAME, cooperativeMatrixFeatures);
    #ifdef VK_EXT_shader_float8
        addOptionalExtension(VK_EXT_SHADER_FLOAT8_EXTENSION_NAME, shaderFloat8Features);
    #endif

        VkPhysicalDeviceVulkan12Features supportedVulkan12Features = {};
        supportedVulkan12Features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
        supportedVulkan12Features.pNext = pOptionalFeatures;

        VkPhysicalDeviceVulkan11Features supportedVulkan11Features = {};
        supportedVulkan11Features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES;
        supportedVulkan11Features.pNext = &supportedVulkan12Features;

        VkPhysicalDeviceFeatures2 supportedFeatures = {};
        supportedFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
        supportedFeatures.pNext = &supportedVulkan11Features;
        vkGetPhysicalDeviceFeatures2(physicalDevice, &supportedFeatures);

        /// Отказоустойчивый доступ к буферам стоит производительности
        cooperativeMatrixFeatures.cooperativeMatrixRobustBufferAccess = VK_FALSE;

        VkPhysicalDeviceFaultFeaturesEXT deviceFaultFeatures = {};
        deviceFaultFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FAULT_FEATURES_EXT;
        deviceFaultFeatures.pNext = pOptionalFeatures;
        deviceFaultFeatures.deviceFault = VK_TRUE;

        VkPhysicalDeviceDynamicRenderingFeaturesKHR dynamicRenderingFeatures = {};
        dynamicRenderingFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES_KHR;
        dynamicRenderingFeatures.pNext = deviceFaultSupported ? &deviceFaultFeatures : pOptionalFeatures;
        dynamicRenderingFeatures.dynamicRendering = dynamicRendering ? VK_TRUE : VK_FALSE;

        VkPhysicalDeviceVulkan11Features vulkan11Features = {};
        vulkan11Features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES;
        vulkan11Features.pNext = &dynamicRenderingFeatures;
        vulkan11Features.storageBuffer16BitAccess = supportedVulkan11Features.storageBuffer16BitAccess;
        vulkan11Features.variablePointers = supportedVulkan11Features.variablePointers;
        vulkan11Features.variablePointersStorageBuffer = supportedVulkan11Features.variablePointersStorageBuffer;

        VkPhysicalDeviceVulkan12Features vulkan12Features = {};
        vulkan12Features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
        vulkan12Features.pNext = &vulkan11Features;
        vulkan12Features.shaderOutputViewportIndex = shaderViewportIndexLayerSupported ? VK_TRUE : VK_FALSE;
        vulkan12Features.shaderOutputLayer = shaderViewportIndexLayerSupported ? VK_TRUE : VK_FALSE;
        vulkan12Features.shaderFloat16 = supportedVulkan12Features.shaderFloat16;
        vulkan12Features.shaderInt8 = supportedVulkan12Features.shaderInt8;
        vulkan12Features.vulkanMemoryModel = supportedVulkan12Features.vulkanMemoryModel;
        vulkan12Features.vulkanMemoryModelDeviceScope = supportedVulkan12Features.vulkanMemoryModelDeviceScope;
        vulkan12Features.descriptorBindingPartiallyBound = supportedVulkan12Features.descriptorBindingPartiallyBound;
        vulkan12Features.separateDepthStencilLayouts = supportedVulkan12Features.separateDepthStencilLayouts;

        bool isFloat8Enabled = false;
    #ifdef VK_EXT_shader_float8
        isFloat8Enabled = shaderFloat8Features.shaderFloat8 == VK_TRUE;
    #endif

        VK_LOG("Tools::CreateLogicalDevice() : optional compute features:"
            "\n\tFloat16 / Int8: {} / {}"
            "\n\t16-bit storage buffer access: {}"
            "\n\tVulkan memory model: {}"
            "\n\tSubgroup size control: {}"
            "\n\tCooperative matrix: {}"
            "\n\tFloat8: {}",
            vulkan12Features.shaderFloat16 == VK_TRUE, vulkan12Features.shaderInt8 == VK_TRUE,
            vulkan11Features.storageBuffer16BitAccess == VK_TRUE,
            vulkan12Features.vulkanMemoryModel == VK_TRUE,
            subgroupSizeControlFeatures.subgroupSizeControl == VK_TRUE,
            cooperativeMatrixFeatures.cooperativeMatrix == VK_TRUE,
            isFloat8Enabled
        );

        VkPhysicalDeviceFeatures2 features2 = {};
        features2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
        features2.pNext = &vulkan12Features;
        vkGetPhysicalDeviceFeatures(physicalDevice, &features2.features);

        SR_UTILS_NS::String extensionsLog;
        for (auto&& pExtension : enabledExtensions) {
            extensionsLog += "\n\t";
            extensionsLog += pExtension;
        }
        VK_GRAPH("Tools::CreateLogicalDevice() : required device extensions: {}", extensionsLog);

        VkDeviceCreateInfo createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
        createInfo.pNext = &features2;
        createInfo.queueCreateInfoCount = static_cast<uint32_t>(queueCreateInfos.size());
        createInfo.pQueueCreateInfos = queueCreateInfos.data();
        createInfo.enabledExtensionCount = static_cast<uint32_t>(enabledExtensions.size());
        createInfo.ppEnabledExtensionNames = enabledExtensions.data();

        /// device layers are forbidden since header 363: VUID-VkDeviceCreateInfo-enabledLayerCount-12384
        if (VK_HEADER_VERSION < 363) {
            createInfo.enabledLayerCount = static_cast<uint32_t>(validationLayers.size());
            createInfo.ppEnabledLayerNames = validationLayers.data();
        }

        VkDevice device = VK_NULL_HANDLE;
        const VkResult result = vkCreateDevice(physicalDevice, &createInfo, nullptr, &device);
        if (result != VK_SUCCESS) {
            VK_ERROR("Tools::CreateLogicalDevice() : failed to create logical device!\n\tReason: {}\n\tDescription: {}",
                Convert::result_to_string(result), Convert::result_to_description(result));
            return VK_NULL_HANDLE;
        }

        return device;
    }

    bool CopyBufferToImage(
        VkCommandBuffer commandBuffer,
        VkBuffer buffer,
        VkDeviceSize bufferOffset,
        VkImage image,
        uint32_t width,
        uint32_t height,
        uint32_t mips,
        VkFormat format,
        bool preparedMipChain
    ) {
        EVK_TRACY_ZONE;

        VkBufferImageCopy region = {};
        region.bufferOffset = bufferOffset;
        region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        region.imageSubresource.layerCount = 1;

        if (!preparedMipChain && !Tools::IsBlockCompressedFormat(format)) {
            region.imageExtent = { width, height, 1 };
            vkCmdCopyBufferToImage(commandBuffer, buffer, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
            return true;
        }

        const Details::TexelBlock block = Details::GetTexelBlock(format);

        for (uint32_t mip = 0; mip < mips; ++mip) {
            const uint32_t mipWidth = EVK_MAX(1u, (width >> mip));
            const uint32_t mipHeight = EVK_MAX(1u, (height >> mip));

            region.imageSubresource.mipLevel = mip;
            region.imageExtent = { mipWidth, mipHeight, 1 };
            vkCmdCopyBufferToImage(commandBuffer, buffer, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);

            const uint64_t blockColumns = (mipWidth + block.width - 1) / block.width;
            const uint64_t blockRows = (mipHeight + block.height - 1) / block.height;
            region.bufferOffset += blockColumns * blockRows * block.bytes;
        }

        return TransitionImageLayoutEx(commandBuffer, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, mips, VK_IMAGE_ASPECT_COLOR_BIT, 1);
    }

    VkSampler CreateSampler(const Types::Device* pDevice, uint32_t mipLevels, VkFilter minFilter, VkFilter magFilter, VkSamplerAddressMode addressMode, VkCompareOp compareOp) {
        if (minFilter < VK_FILTER_NEAREST || minFilter >= VK_FILTER_MAX_ENUM) {
            VK_HALT("Tools::CreateSampler() : invalid min filter!");
            return VK_NULL_HANDLE;
        }

        if (magFilter < VK_FILTER_NEAREST || magFilter >= VK_FILTER_MAX_ENUM) {
            VK_HALT("Tools::CreateSampler() : invalid mag filter!");
            return VK_NULL_HANDLE;
        }

        const bool isAnisotropyEnabled = pDevice->SamplerAnisotropyEnabled();

        VkSamplerCreateInfo samplerCreateInfo = Tools::Initializers::SamplerCreateInfo();
        samplerCreateInfo.magFilter = magFilter;
        samplerCreateInfo.minFilter = minFilter;
        samplerCreateInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
        samplerCreateInfo.addressModeU = addressMode;
        samplerCreateInfo.addressModeV = addressMode;
        samplerCreateInfo.addressModeW = addressMode;
        samplerCreateInfo.mipLodBias = 0.0f;
        samplerCreateInfo.compareOp = compareOp;
        samplerCreateInfo.minLod = 0.0f;
        samplerCreateInfo.maxLod = static_cast<float_t>(mipLevels);
        samplerCreateInfo.maxAnisotropy = isAnisotropyEnabled ? pDevice->GetMaxSamplerAnisotropy() : 1.0f;
        samplerCreateInfo.anisotropyEnable = isAnisotropyEnabled ? VK_TRUE : VK_FALSE;
        samplerCreateInfo.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;

        VkSampler sampler = VK_NULL_HANDLE;
        if (vkCreateSampler(*pDevice, &samplerCreateInfo, nullptr, &sampler) != VK_SUCCESS) {
            VK_ERROR("Tools::CreateSampler() : failed to create vulkan sampler!");
            return VK_NULL_HANDLE;
        }

        return sampler;
    }

    VkImageLayout FindDepthFormatLayout(VkImageAspectFlags aspectMask, bool readOnly) {
        if (!(aspectMask & (VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT))) {
            VK_HALT("Tools::FindDepthFormatLayout() : unknown aspect mask!");
            return VK_IMAGE_LAYOUT_UNDEFINED;
        }

        return readOnly ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    }

    bool TransitionImageLayoutEx(
        VkCommandBuffer commandBuffer,
        VkImage image,
        VkImageLayout oldLayout,
        VkImageLayout newLayout,
        uint32_t mipLevels,
        VkImageAspectFlags aspectMask,
        uint32_t layerCount
    ) {
        EVK_TRACY_ZONE;

        if (oldLayout == newLayout) {
            return true;
        }

        /// a direct transition from undefined to a read only layout is reported by the validation:
        /// BestPractices-ImageMemoryBarrier-TransitionUndefinedToReadOnly
        if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED) {
            VkImageLayout intermediateLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            if (newLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
                intermediateLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            }
            else if (newLayout == VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL) {
                intermediateLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            }

            if (intermediateLayout != VK_IMAGE_LAYOUT_UNDEFINED) {
                return TransitionImageLayoutEx(commandBuffer, image, oldLayout, intermediateLayout, mipLevels, aspectMask, layerCount) &&
                       TransitionImageLayoutEx(commandBuffer, image, intermediateLayout, newLayout, mipLevels, aspectMask, layerCount);
            }
        }

        for (auto&& transition : Details::ImageLayoutTransitions) {
            if (transition.oldLayout != oldLayout || transition.newLayout != newLayout) {
                continue;
            }

            VkImageMemoryBarrier barrier = {};
            barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
            barrier.srcAccessMask = transition.srcAccess;
            barrier.dstAccessMask = transition.dstAccess;
            barrier.oldLayout = oldLayout;
            barrier.newLayout = newLayout;
            barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            barrier.image = image;
            barrier.subresourceRange.aspectMask = aspectMask;
            barrier.subresourceRange.levelCount = mipLevels;
            barrier.subresourceRange.layerCount = layerCount;

            vkCmdPipelineBarrier(commandBuffer, transition.srcStage, transition.dstStage, 0, 0, nullptr, 0, nullptr, 1, &barrier);
            return true;
        }

        VK_ERROR("Tools::TransitionImageLayoutEx() : unsupported layout transition! Old layout: {}, new layout: {}",
            static_cast<int32_t>(oldLayout), static_cast<int32_t>(newLayout));

        return false;
    }
}
