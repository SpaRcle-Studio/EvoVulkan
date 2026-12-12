//
// Created by Nikita on 12.04.2021.
//

#include <EvoVulkan/Types/Device.h>

#include <EvoVulkan/Tools/VulkanDebug.h>
#include <EvoVulkan/Tools/FileSystem.h>
#include <EvoVulkan/Tools/VulkanConverter.h>
#include <EvoVulkan/Tools/DeviceTools.h>
#include <EvoVulkan/Profile.h>

namespace EvoVulkan::Types {
    Device::Device(Instance *pInstance, FamilyQueues* pQueues, VkPhysicalDevice physicalDevice, VkDevice logicalDevice)
        : m_instance(pInstance)
        , m_familyQueues(pQueues)
        , m_physicalDevice(physicalDevice)
        , m_logicalDevice(logicalDevice)
    { }

    Device::~Device() {
        VK_LOG("Device::Destroy() : destroying vulkan device...");

	#if defined(EVO_VULKAN_TRACY_GPU_PROFILER)
        if (m_logicalDevice) {
            vkDeviceWaitIdle(m_logicalDevice);
        }

        if (m_tracyVulkanCommandPool) {
            vkDestroyCommandPool(m_logicalDevice, m_tracyVulkanCommandPool, nullptr);
            m_tracyVulkanCommandPool = VK_NULL_HANDLE;
            m_tracyVulkanCommandBuffer = VK_NULL_HANDLE;
        }
	#endif

        if (m_familyQueues) {
            delete m_familyQueues;
            m_familyQueues = nullptr;
        }

        if (m_logicalDevice) {
            vkDestroyDevice(m_logicalDevice, nullptr);
            m_logicalDevice = VK_NULL_HANDLE;
        }
    }

    Device* Device::Create(EvoDeviceCreateInfo info) {
        VK_GRAPH("Device::Create() : creating vulkan device...");

        VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
        VkDevice         logicalDevice  = VK_NULL_HANDLE;

        //!=============================================================================================================

        auto&& devices = Tools::GetAllDevices(*info.pInstance);
        if (devices.empty()) {
            VK_ERROR("Device::Create() : not found device with vulkan support!");
            return nullptr;
        }

        for (const auto& device : devices) {
            VK_LOG("Device::Create() : found device - " + Tools::GetDeviceName(device));
        }

        std::vector<Tools::DeviceSelectionInfo> deviceInfos;

        for (auto&& physDev : devices) {
            if (Tools::IsDeviceSuitable(physDev, info.pSurface ? (*info.pSurface) : VkSurfaceKHR(), info.extensions)) {
                deviceInfos.emplace_back(Tools::GetSelectionDeviceInfo(physDev));
            }
            else {
                VK_WARN("Device::Create() : device \"" + Tools::GetDeviceName(physDev) + "\" isn't suitable!");
            }
        }

        physicalDevice = Tools::SelectBetterDevice(deviceInfos);
        if (physicalDevice == VK_NULL_HANDLE) {
            std::string msg = std::string();

            for (auto extension : info.extensions) {
                msg += "\n\t";
                msg += extension;
            }

            VK_ERROR("Device::Create() : not found suitable device! \nExtensions: " + msg);

            return nullptr;
        }
        else {
            VK_LOG("Device::Create() : choosing \"" + Tools::GetDeviceName(physicalDevice) + "\" device.");
        }

        if (Tools::GetDeviceName(physicalDevice).find("llvmpipe") != std::string::npos) {
            VK_WARN("Device::Create() : llvmpipe is chosen!"
                    "\n\tMake sure you have proper video drivers installed and that your GPU supports Vulkan!"
            );
        }

        auto&& supportedExtensions = Tools::GetSupportedDeviceExtensions(physicalDevice);
        VK_LOG("Device::Create() : supported device extensions count: " + std::to_string(supportedExtensions.size()));

        std::string supportedExtMsg = "Device::Create() : supported device extensions:";
        for (auto&& extension : supportedExtensions) {
            supportedExtMsg.append("\n\t").append(extension);
        }
        VK_LOG(supportedExtMsg);

        if (Tools::IsExtensionSupported(physicalDevice, VK_KHR_SWAPCHAIN_EXTENSION_NAME)) {
            info.extensions.emplace_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
        }
        else {
            VK_ERROR("Device::Create() : device not support's extension \"" + std::string(VK_KHR_SWAPCHAIN_EXTENSION_NAME) + "\", rendering impossible!");
            return nullptr;
        }

        const bool deviceFaultExtensionSupported = Tools::IsExtensionSupported(physicalDevice, VK_EXT_DEVICE_FAULT_EXTENSION_NAME);
        if (deviceFaultExtensionSupported) {
            info.extensions.emplace_back(VK_EXT_DEVICE_FAULT_EXTENSION_NAME);
            VK_LOG("Device::Create() : device fault extension is supported and enabled!");
        }
        else {
            VK_LOG("Device::Create() : device fault extension is not supported!");
        }

        bool shaderViewportIndexLayerSupported = true;

        /// Enabled by default in Vulkan 1.2+
        {
            VkPhysicalDeviceVulkan12Features supported12Features = {};
            supported12Features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;

            VkPhysicalDeviceFeatures2 feat2 = {};
            feat2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
            feat2.pNext = &supported12Features;
            vkGetPhysicalDeviceFeatures2(physicalDevice, &feat2);

            const bool supportsShaderViewport = supported12Features.shaderOutputViewportIndex == VK_TRUE && supported12Features.shaderOutputLayer == VK_TRUE;
            const bool isExtensionEnabled = info.pInstance->GetVersion() >= VK_API_VERSION_1_2 || Tools::IsExtensionSupported(physicalDevice, VK_EXT_SHADER_VIEWPORT_INDEX_LAYER_EXTENSION_NAME);

            if (supportsShaderViewport && isExtensionEnabled) {
                if (info.pInstance->GetVersion() < VK_API_VERSION_1_2) {
                    info.extensions.emplace_back(VK_EXT_SHADER_VIEWPORT_INDEX_LAYER_EXTENSION_NAME);
                    VK_LOG("Device::Create() : enabled extension " + std::string(VK_EXT_SHADER_VIEWPORT_INDEX_LAYER_EXTENSION_NAME));
                }
                else {
                    VK_LOG("Device::Create() : shader viewport index and layer features are supported and enabled by default in Vulkan 1.2+");
                }
                shaderViewportIndexLayerSupported = true;
            }
            else {
                VK_LOG("Device::Create() : extension " + std::string(VK_EXT_SHADER_VIEWPORT_INDEX_LAYER_EXTENSION_NAME) + " is not supported!");
                shaderViewportIndexLayerSupported = false;
            }
        }

        if (Tools::IsExtensionSupported(physicalDevice, VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME)) {
            info.extensions.emplace_back(VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME);
            info.extensions.emplace_back(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME);
            info.extensions.emplace_back(VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME);
        }

        if (info.dynamicRendering && Tools::IsExtensionSupported(physicalDevice, VK_KHR_DYNAMIC_RENDERING_EXTENSION_NAME)) {
            info.extensions.emplace_back(VK_KHR_DYNAMIC_RENDERING_EXTENSION_NAME);
            VK_LOG("Device::Create() : dynamic rendering is supported and enabled!");
        }
        else if (info.dynamicRendering) {
            VK_INFO("Device::Create() : dynamic rendering is not supported but requested!");
            info.dynamicRendering = false;
        }
        else {
            VK_LOG("Device::Create() : dynamic rendering is not requested.");
        }

        FamilyQueues* pQueues = FamilyQueues::Find(physicalDevice, info.pSurface);

        if (!pQueues) {
            VK_ERROR("Device::Create() : failed to find family queues!");
            return nullptr;
        }

        if (!pQueues->IsComplete()) {
            VK_ERROR("Device::Create() : family queues isn't complete!");
            delete pQueues;
            return nullptr;
        }

        //!=============================================================================================================

        VkPhysicalDeviceLineRasterizationFeaturesEXT lineRasterizationFeaturesExt = {};
        lineRasterizationFeaturesExt.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_LINE_RASTERIZATION_FEATURES_EXT;
        lineRasterizationFeaturesExt.pNext = nullptr;

        VkPhysicalDeviceFeatures2 deviceFeatures2 = {};
        deviceFeatures2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
        deviceFeatures2.pNext = &lineRasterizationFeaturesExt;

        vkGetPhysicalDeviceFeatures2(physicalDevice, &deviceFeatures2);

        VK_LOG(std::string("Device::Create() : VkPhysicalDeviceLineRasterizationFeaturesEXT: ")
           .append("\n\trectangularLines = ").append(lineRasterizationFeaturesExt.rectangularLines ? "True" : "False")
           .append("\n\tbresenhamLines = ").append(lineRasterizationFeaturesExt.bresenhamLines ? "True" : "False")
           .append("\n\tsmoothLines = ").append(lineRasterizationFeaturesExt.smoothLines ? "True" : "False")
           .append("\n\tstippledRectangularLines = ").append(lineRasterizationFeaturesExt.stippledRectangularLines ? "True" : "False")
           .append("\n\tstippledBresenhamLines = ").append(lineRasterizationFeaturesExt.stippledBresenhamLines ? "True" : "False")
           .append("\n\tstippledSmoothLines = ").append(lineRasterizationFeaturesExt.stippledSmoothLines ? "True" : "False")
        );

        //!=============================================================================================================

        //deviceFeatures.fillModeNonSolid  = true;
        //deviceFeatures.samplerAnisotropy = true;
        //deviceFeatures.textureCompressionBC       = true;
        ////deviceFeatures.textureCompressionETC2     = true;
        ////deviceFeatures.textureCompressionASTC_LDR = true;

        logicalDevice = Tools::CreateLogicalDevice(
            info.pInstance,
            physicalDevice,
            pQueues,
            info.extensions,
            info.validationLayers,
            info.dynamicRendering,
            shaderViewportIndexLayerSupported);

        if (logicalDevice == VK_NULL_HANDLE) {
            VK_ERROR("Device::Create() : failed create logical device!");
            delete pQueues;
            return nullptr;
        }

        if (!pQueues->Initialize(logicalDevice)) {
            vkDestroyDevice(logicalDevice, nullptr);
            delete pQueues;
            return nullptr;
        }

	#if defined(EVO_VULKAN_TRACY_GPU_PROFILER) && defined(EVO_VULKAN_TRACY_PROFILER)
        VkCommandPoolCreateInfo tracyCommandPoolInfo = {};
        tracyCommandPoolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        tracyCommandPoolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        tracyCommandPoolInfo.queueFamilyIndex = static_cast<uint32_t>(pQueues->GetGraphicsIndex());

        VkCommandPool tracyCommandPool = VK_NULL_HANDLE;
        VkCommandBuffer tracyCommandBuffer = VK_NULL_HANDLE;
        VkCommandBufferAllocateInfo tracyCommandBufferInfo = {};
        tracyCommandBufferInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        tracyCommandBufferInfo.commandPool = tracyCommandPool;
        tracyCommandBufferInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        tracyCommandBufferInfo.commandBufferCount = 1;

        if (vkCreateCommandPool(logicalDevice, &tracyCommandPoolInfo, nullptr, &tracyCommandPool) != VK_SUCCESS) {
            VK_ERROR("Device::Create() : failed to create Tracy Vulkan command pool!");
            vkDestroyDevice(logicalDevice, nullptr);
            delete pQueues;
            return nullptr;
        }

        tracyCommandBufferInfo.commandPool = tracyCommandPool;
        if (vkAllocateCommandBuffers(logicalDevice, &tracyCommandBufferInfo, &tracyCommandBuffer) != VK_SUCCESS) {
            VK_ERROR("Device::Create() : failed to allocate Tracy Vulkan command buffer!");
            vkDestroyCommandPool(logicalDevice, tracyCommandPool, nullptr);
            vkDestroyDevice(logicalDevice, nullptr);
            delete pQueues;
            return nullptr;
        }

	#endif
        auto&& pDevice = new Device(info.pInstance, pQueues, physicalDevice, logicalDevice);

	#if defined(EVO_VULKAN_TRACY_GPU_PROFILER) && defined(EVO_VULKAN_TRACY_PROFILER)
        pDevice->m_tracyVulkanCommandPool = tracyCommandPool;
        pDevice->m_tracyVulkanCommandBuffer = tracyCommandBuffer;
	#endif

        pDevice->m_dynamicRenderingSupport = info.dynamicRendering;
        pDevice->m_shaderViewportIndexLayerSupported = shaderViewportIndexLayerSupported;
        pDevice->m_deviceFaultExtensionSupported = deviceFaultExtensionSupported;
        pDevice->m_deviceFeatures2 = deviceFeatures2;
        pDevice->CheckRayTracing(info.rayTracing);

        if (!pDevice->Initialize(info.enableSampleShading, info.multisampling, 64)) {
            VK_ERROR("Device::Create() : failed to initialize device!");
            delete pDevice;
            return nullptr;
        }

        VK_LOG("Device::Create() : the device is successfully initialized!");

        return pDevice;
    }

    bool Device::Initialize(bool enableSampleShading, bool multisampling, uint32_t sampleCount) {
        m_enableSampleShading = enableSampleShading;
        m_multisampling = multisampling;

        /// Gather physical device memory properties
        vkGetPhysicalDeviceMemoryProperties(m_physicalDevice, &m_memoryProperties);

        m_enableSamplerAnisotropy = m_deviceFeatures2.features.samplerAnisotropy;

        m_maxSamplerAnisotropy = Tools::GetMaxSamplerAnisotropy(m_physicalDevice);
        m_deviceName = Tools::GetDeviceName(m_physicalDevice);

        /// device->m_maxCountMSAASamples = calculate...
        if (m_multisampling) {
            VK_LOG("Device::Initialize() : multisampling is required...");

            if (sampleCount <= 0) {
                m_maxCountMSAASamples = Tools::GetMaxUsableSampleCount(m_physicalDevice);
            }
            else {
                auto&& maxSampleCount = Tools::Convert::SampleCountToInt(Tools::GetMaxUsableSampleCount(m_physicalDevice));
                if (sampleCount > maxSampleCount) {
                    m_maxCountMSAASamples = Tools::Convert::IntToSampleCount(maxSampleCount);
                    VK_LOG("Device::Initialize() : sample count is " + std::to_string(sampleCount) + ", but max sample count is " + std::to_string(maxSampleCount));
                    if (m_maxCountMSAASamples == VK_SAMPLE_COUNT_FLAG_BITS_MAX_ENUM) {
                        VK_ERROR("Device::Initialize() : incorrect truncated sample count! Count: " + std::to_string(sampleCount));
                        return false;
                    }
                }
                else {
                    m_maxCountMSAASamples = Tools::Convert::IntToSampleCount(sampleCount);
                    if (m_maxCountMSAASamples == VK_SAMPLE_COUNT_FLAG_BITS_MAX_ENUM) {
                        VK_ERROR("Device::Initialize() : incorrect sample count! Count: " + std::to_string(sampleCount));
                        return false;
                    }
                }
            }
        }

        return true;
    }

    bool Device::IsReady() const {
        return m_logicalDevice &&
               m_physicalDevice &&
               m_familyQueues &&
               m_familyQueues->IsReady();
    }

    FamilyQueues* Device::GetQueues() const {
        return m_familyQueues;
    }

    uint32_t Device::GetMemoryType(
            uint32_t typeBits,
            VkMemoryPropertyFlags properties,
            VkBool32 *memTypeFound) const
    {
        for (uint32_t i = 0; i < m_memoryProperties.memoryTypeCount; ++i) {
            if ((typeBits & 1) == 1) {
                if ((m_memoryProperties.memoryTypes[i].propertyFlags & properties) == properties) {
                    if (memTypeFound) {
                        *memTypeFound = true;
                    }
                    return i;
                }
            }
            typeBits >>= 1;
        }

        if (memTypeFound) {
            *memTypeFound = false;
            return 0;
        }

        VK_ERROR("Device::GetMemoryType() : could not find a matching memory type!");

        return UINT32_MAX;
    }

    bool Device::IsSupportLinearBlitting(const VkFormat& imageFormat) const {
        EVK_TRACY_ZONE;
        /// Check if image format supports linear blitting
        VkFormatProperties formatProperties;
        vkGetPhysicalDeviceFormatProperties(m_physicalDevice, imageFormat, &formatProperties);

        return (formatProperties.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT);
    }

    VkCommandPool Device::CreateCommandPool(VkCommandPoolCreateFlags flagBits) const {
        VkCommandPoolCreateInfo commandPoolCreateInfo = {
                VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
                nullptr,
                flagBits,
                static_cast<uint32_t>(GetQueues()->GetGraphicsIndex())
            };

        VkCommandPool cmdPool = VK_NULL_HANDLE;
        if (vkCreateCommandPool(*this, &commandPoolCreateInfo, nullptr, &cmdPool) != VK_SUCCESS) {
            VK_ERROR("Device::CreateCommandPool() : failed to create command pool!");
            return VK_NULL_HANDLE;
        }

        return cmdPool;
    }

    uint8_t Device::GetMSAASamplesCount() const {
        return Tools::Convert::SampleCountToInt(m_maxCountMSAASamples);
    }

    bool Device::IsExtensionSupported(const std::string& extension) const {
        return Tools::IsExtensionSupported(m_physicalDevice, extension);
    }

    void Device::CheckRayTracing(bool isRequested) {
        const bool isRayTraceSupport = IsExtensionSupported(VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME);

        if (isRequested) {
            if (isRayTraceSupport) {
                VK_LOG("Device::CheckRayTracing() : ray-tracing was requested and is supported!");

                m_RTProps.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_PROPERTIES_KHR;
                m_RTProps.pNext = nullptr;
                m_RTProps.maxRayRecursionDepth = 0;
                /// m_RTProps.shaderHeaderSize = 0;

                VkPhysicalDeviceProperties2 devProps;
                devProps.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
                devProps.pNext = &m_RTProps;
                devProps.properties = { };

                vkGetPhysicalDeviceProperties2(m_physicalDevice, &devProps);

                VK_LOG(std::string("Device::CheckRayTracing() : VkPhysicalDeviceRayTracingPipelinePropertiesKHR: ")
                   .append("\n\tshaderGroupHandleSize = " + std::to_string(m_RTProps.shaderGroupHandleSize))
                   .append("\n\tmaxRayRecursionDepth = " + std::to_string(m_RTProps.maxRayRecursionDepth))
                   .append("\n\tmaxShaderGroupStride = " + std::to_string(m_RTProps.maxShaderGroupStride))
                   .append("\n\tshaderGroupBaseAlignment = " + std::to_string(m_RTProps.shaderGroupBaseAlignment))
                   .append("\n\tshaderGroupHandleCaptureReplaySize = " + std::to_string(m_RTProps.shaderGroupHandleCaptureReplaySize))
                   .append("\n\tmaxRayDispatchInvocationCount = " + std::to_string(m_RTProps.maxRayDispatchInvocationCount))
                   .append("\n\tshaderGroupHandleAlignment = " + std::to_string(m_RTProps.shaderGroupHandleAlignment))
                   .append("\n\tmaxRayHitAttributeSize = " + std::to_string(m_RTProps.maxRayHitAttributeSize))
                );

                m_rayTracingSupported = true;
            }
            else {
                VK_LOG("Device::CheckRayTracing() : ray-tracing was requested but is not supported!");
            }
        }
        else {
            if (isRayTraceSupport) {
                VK_LOG("Device::CheckRayTracing() : ray-tracing is supported!");
            }
            else {
                VK_LOG("Device::CheckRayTracing() : ray-tracing is not supported!");
            }
        }
    }

    VkFormat Device::GetDepthFormat() const {
        VkFormat depthFormat = VK_FORMAT_UNDEFINED;

        //! Find supported depth format
        //! We prefer 24 bits of depth and 8 bits of stencil, but that may not be supported by all implementations
        //std::vector<VkFormat> depthFormats = { VK_FORMAT_D24_UNORM_S8_UINT, VK_FORMAT_D16_UNORM_S8_UINT, VK_FORMAT_D16_UNORM };

        std::vector<VkFormat> depthFormats = {
                VK_FORMAT_D32_SFLOAT_S8_UINT,
                VK_FORMAT_D32_SFLOAT,
                VK_FORMAT_D24_UNORM_S8_UINT,
                VK_FORMAT_D16_UNORM_S8_UINT,
                VK_FORMAT_D16_UNORM
        };

        for (auto& format : depthFormats) {
            VkFormatProperties formatProps;
            vkGetPhysicalDeviceFormatProperties(m_physicalDevice, format, &formatProps);
            //! Format must support depth stencil attachment for optimal tiling
            if (formatProps.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) {
                depthFormat = format;
                break;
            }
        }

        return depthFormat;
    }

    void Device::WaitGraphicsQueueIdle() const {
        EVK_TRACY_ZONE;

        if (auto&& pQueues = GetQueues()) {
            if (auto&& pGraphicsQueue = pQueues->GetGraphicsQueue()) {
                vkQueueWaitIdle(pGraphicsQueue);
            }
        }
    }

    void Device::WaitQueuesIdle() const {
        EVK_TRACY_ZONE;

        if (!m_familyQueues) {
            return;
        }

        if (auto&& pQueue = m_familyQueues->GetGraphicsQueue()) {
            vkQueueWaitIdle(pQueue);
        }

        if (auto&& pQueue = m_familyQueues->GetPresentQueue()) {
            vkQueueWaitIdle(pQueue);
        }
    }

    bool Device::WaitForFence(const VkFence& fence) const {
        if (m_isLost) {
            return false;
        }

        constexpr uint64_t second = 1000000000ull;
        const VkResult result = vkWaitForFences(m_logicalDevice, 1, &fence, VK_TRUE, FenceTimeoutSeconds * second);
        if (result == VK_SUCCESS) {
            return true;
        }

        if (result == VK_TIMEOUT) {
            VK_ERROR("Device::WaitForFence() : GPU does not respond for " + std::to_string(FenceTimeoutSeconds) + " seconds!");
        }
        else {
            VK_ERROR("Device::WaitForFence() : failed to wait for fence! Reason: " + Tools::Convert::result_to_description(result));
        }

        OnDeviceLost();
        return false;
    }

    void Device::OnDeviceLost() const {
        if (m_isLost) {
            return;
        }
        m_isLost = true;

        VK_ERROR("Device::OnDeviceLost() : device is lost!");

        if (!m_deviceFaultExtensionSupported) {
            VK_LOG("Device::OnDeviceLost() : device fault extension is not supported, cannot get device fault info!");
            return;
        }

        auto pVkGetDeviceFaultInfoEXT = (PFN_vkGetDeviceFaultInfoEXT)vkGetDeviceProcAddr(m_logicalDevice, "vkGetDeviceFaultInfoEXT");
        if (!pVkGetDeviceFaultInfoEXT) {
            VK_ERROR("Device::OnDeviceLost() : failed to get vkGetDeviceFaultInfoEXT function pointer!");
            return;
        }

        VkDeviceFaultCountsEXT faultCounts = {};
        faultCounts.sType = VK_STRUCTURE_TYPE_DEVICE_FAULT_COUNTS_EXT;
        faultCounts.pNext = nullptr;

        VkResult result = pVkGetDeviceFaultInfoEXT(m_logicalDevice, &faultCounts, nullptr);
        if (result != VK_SUCCESS) {
            VK_ERROR("Device::OnDeviceLost() : failed to get device fault counts! Reason: " + Tools::Convert::result_to_description(result));
            return;
        }

        std::vector<VkDeviceFaultAddressInfoEXT> addressInfos(faultCounts.addressInfoCount);
        std::vector<VkDeviceFaultVendorInfoEXT> vendorInfos(faultCounts.vendorInfoCount);

        VkDeviceFaultInfoEXT faultInfo = {};
        faultInfo.sType = VK_STRUCTURE_TYPE_DEVICE_FAULT_INFO_EXT;
        faultInfo.pNext = nullptr;
        faultInfo.pAddressInfos = addressInfos.empty() ? nullptr : addressInfos.data();
        faultInfo.pVendorInfos = vendorInfos.empty() ? nullptr : vendorInfos.data();

        result = pVkGetDeviceFaultInfoEXT(m_logicalDevice, &faultCounts, &faultInfo);
        if (result != VK_SUCCESS) {
            VK_ERROR("Device::OnDeviceLost() : failed to get device fault info! Reason: " + Tools::Convert::result_to_description(result));
            return;
        }

        std::string faultInfoMsg;
        faultInfoMsg.reserve(2048);

        faultInfoMsg += "Device::OnDeviceLost() : device fault info:";
        faultInfoMsg += "\n\tDescription: " + std::string(faultInfo.description, strnlen(faultInfo.description, VK_MAX_DESCRIPTION_SIZE));
        faultInfoMsg += "\n\tFault counts:";
        faultInfoMsg += "\n\t\tAddress info count: " + std::to_string(faultCounts.addressInfoCount);
        faultInfoMsg += "\n\t\tVendor info count: " + std::to_string(faultCounts.vendorInfoCount);

        faultInfoMsg += "\n\tAddress infos:";
        for (const auto& addressInfo : addressInfos) {
            faultInfoMsg += "\n\t\tAddress type: " + Tools::Convert::address_type_to_string(addressInfo.addressType);
            faultInfoMsg += "\n\t\tReported address: " + Tools::Convert::address_to_string(addressInfo.reportedAddress);
            faultInfoMsg += "\n\t\tAddress precision: " + std::to_string(addressInfo.addressPrecision);
        }

        faultInfoMsg += "\n\tVendor infos:";
        for (const auto& vendorInfo : vendorInfos) {
            faultInfoMsg += "\n\t\tDescription: " + std::string(vendorInfo.description, strnlen(vendorInfo.description, VK_MAX_DESCRIPTION_SIZE));
            faultInfoMsg += "\n\t\tVendor fault code: " + std::to_string(vendorInfo.vendorFaultCode) + " | " + Tools::Convert::address_to_string(vendorInfo.vendorFaultCode);
            faultInfoMsg += "\n\t\tVendor fault data: " + std::to_string(vendorInfo.vendorFaultData) + " | " + Tools::Convert::address_to_string(vendorInfo.vendorFaultData);
        }

        VK_ERROR(faultInfoMsg);
    }

    void Device::SimulateDeviceLost() const {
        VK_ERROR("Device::SimulateDeviceLost() : imitating device lost!");

        WaitGraphicsQueueIdle();
        WaitQueuesIdle();

        /**
            #version 450
            void main() { while(true) {} }
        */
        const uint32_t crashShaderSPV[] = {
            0x07230203, 0x00010000, 0x000d000a, 0x0000000d, 0x00000000, 0x00020011, 0x00000001, 0x0006000b,
            0x00000001, 0x4c534c47, 0x6474732e, 0x3035342e, 0x00000000, 0x0003000e, 0x00000000, 0x00000001,
            0x0005000f, 0x00000005, 0x00000004, 0x6e69616d, 0x00000000, 0x00060010, 0x00000004, 0x00000011,
            0x00000001, 0x00000001, 0x00000001, 0x00030003, 0x00000002, 0x000001c2, 0x000a0004, 0x475f4c47,
            0x4c474f4f, 0x70635f45, 0x74735f70, 0x5f656c79, 0x656e696c, 0x7269645f, 0x69746365, 0x00006576,
            0x00080004, 0x475f4c47, 0x4c474f4f, 0x6e695f45, 0x64756c63, 0x69645f65, 0x74636572, 0x00657669,
            0x00040005, 0x00000004, 0x6e69616d, 0x00000000, 0x00020013, 0x00000002, 0x00030021, 0x00000003,
            0x00000002, 0x00020014, 0x0000000b, 0x00030029, 0x0000000b, 0x0000000c, 0x00050036, 0x00000002,
            0x00000004, 0x00000000, 0x00000003, 0x000200f8, 0x00000005, 0x000200f9, 0x00000006, 0x000200f8,
            0x00000006, 0x000400f6, 0x00000008, 0x00000009, 0x00000000, 0x000200f9, 0x0000000a, 0x000200f8,
            0x0000000a, 0x000400fa, 0x0000000c, 0x00000007, 0x00000008, 0x000200f8, 0x00000007, 0x000200f9,
            0x00000009, 0x000200f8, 0x00000009, 0x000200f9, 0x00000006, 0x000200f8, 0x00000008, 0x000100fd,
            0x00010038,
        };

        VkCommandPool cmdPool;
        {
            VkCommandPoolCreateInfo poolInfo{};
            poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
            poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
            poolInfo.queueFamilyIndex = GetQueues()->GetGraphicsIndex();
            vkCreateCommandPool(m_logicalDevice, &poolInfo, nullptr, &cmdPool);
        }

        VkCommandBuffer cmd;
        {
            VkCommandBufferAllocateInfo allocInfo{};
            allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
            allocInfo.commandPool = cmdPool;
            allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
            allocInfo.commandBufferCount = 1;

            vkAllocateCommandBuffers(m_logicalDevice, &allocInfo, &cmd);
        }

        VkShaderModule shaderModule;
        {
            VkShaderModuleCreateInfo modInfo{};
            modInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
            modInfo.codeSize = sizeof(crashShaderSPV);
            modInfo.pCode = crashShaderSPV;
            vkCreateShaderModule(m_logicalDevice, &modInfo, nullptr, &shaderModule);
        }

        VkPipelineLayout pipelineLayout;
        {
            VkPipelineLayoutCreateInfo layoutInfo{};
            layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
            vkCreatePipelineLayout(m_logicalDevice, &layoutInfo, nullptr, &pipelineLayout);
        }

        VkPipeline pipeline;
        {
            VkComputePipelineCreateInfo pipelineInfo{};
            pipelineInfo.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
            pipelineInfo.layout = pipelineLayout;
            VkPipelineShaderStageCreateInfo stage{};
            stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
            stage.module = shaderModule;
            stage.pName = "main";
            pipelineInfo.stage = stage;
            vkCreateComputePipelines(m_logicalDevice, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &pipeline);
        }

        {
            VkCommandBufferBeginInfo beginInfo{};
            beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
            vkBeginCommandBuffer(cmd, &beginInfo);
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
            // 🔥 огромный dispatch, бесконечный цикл в shader
            vkCmdDispatch(cmd, 1024, 1024, 1);
            vkEndCommandBuffer(cmd);
        }

        VkFence fence;
        {
            VkFenceCreateInfo fenceInfo{};
            fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
            vkCreateFence(m_logicalDevice, &fenceInfo, nullptr, &fence);

            VkSubmitInfo submit{};
            submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
            submit.commandBufferCount = 1;
            submit.pCommandBuffers = &cmd;

            vkQueueSubmit(GetQueues()->GetGraphicsQueue(), 1, &submit, fence);

            VkResult result = vkWaitForFences(m_logicalDevice, 1, &fence, VK_TRUE, UINT64_MAX);
            if (result == VK_ERROR_DEVICE_LOST) {
                VK_ERROR("Device::SimulateDeviceLost() : device lost detected as expected!");
                OnDeviceLost();
            }
            else {
                VK_ERROR("Device::SimulateDeviceLost() : expected device lost, but got: " + Tools::Convert::result_to_description(result));
            }

            vkDestroyFence(m_logicalDevice, fence, nullptr);
        }

        vkDestroyPipeline(m_logicalDevice, pipeline, nullptr);
        vkDestroyPipelineLayout(m_logicalDevice, pipelineLayout, nullptr);
        vkDestroyShaderModule(m_logicalDevice, shaderModule, nullptr);
        vkDestroyCommandPool(m_logicalDevice, cmdPool, nullptr);
    }
}
