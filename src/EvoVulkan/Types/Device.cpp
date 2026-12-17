//
// Created by Nikita on 12.04.2021.
//

#include <EvoVulkan/Types/Device.h>

#include <EvoVulkan/Tools/VulkanTools.h>
#include <EvoVulkan/Tools/DeviceTools.h>

namespace EvoVulkan::Types {
    namespace Details {
        static VkPhysicalDevice SelectPhysicalDevice(const EvoDeviceCreateInfo& info) {
            const VkSurfaceKHR surface = info.pSurface ? static_cast<VkSurfaceKHR>(*info.pSurface) : VK_NULL_HANDLE;

            SR_UTILS_NS::Vector<Tools::DeviceSelectionInfo> suitableDevices;
            for (auto&& physicalDevice : Tools::GetAllDevices(*info.pInstance)) {
                if (Tools::IsDeviceSuitable(physicalDevice, surface, info.extensions)) {
                    suitableDevices.emplace_back(Tools::GetSelectionDeviceInfo(physicalDevice));
                }
                else {
                    VK_WARN("Device::SelectPhysicalDevice() : device \"{}\" isn't suitable!", Tools::GetDeviceName(physicalDevice));
                }
            }

            return Tools::SelectBetterDevice(suitableDevices);
        }

        /// gl_Layer and gl_ViewportIndex in a vertex shader
        static bool IsShaderViewportIndexLayerSupported(VkPhysicalDevice physicalDevice) {
            VkPhysicalDeviceVulkan12Features vulkan12Features = {};
            vulkan12Features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;

            VkPhysicalDeviceFeatures2 features2 = {};
            features2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
            features2.pNext = &vulkan12Features;
            vkGetPhysicalDeviceFeatures2(physicalDevice, &features2);

            return vulkan12Features.shaderOutputViewportIndex == VK_TRUE && vulkan12Features.shaderOutputLayer == VK_TRUE;
        }

        static SR_UTILS_NS::String AddressToString(uint64_t address) {
            return SR_FORMAT("0x{:016X}", address);
        }
    }

    Device::Device(Instance* pInstance, FamilyQueues* pQueues, VkPhysicalDevice physicalDevice, VkDevice logicalDevice)
        : m_instance(pInstance)
        , m_familyQueues(pQueues)
        , m_physicalDevice(physicalDevice)
        , m_logicalDevice(logicalDevice)
    { }

    Device::~Device() {
        VK_LOG("Device::Destroy() : destroying vulkan device...");

    #if defined(EVO_VULKAN_TRACY_GPU_PROFILER)
        vkDeviceWaitIdle(m_logicalDevice);

        if (m_tracyVulkanCommandPool) {
            vkDestroyCommandPool(m_logicalDevice, m_tracyVulkanCommandPool, nullptr);
            m_tracyVulkanCommandPool = VK_NULL_HANDLE;
            m_tracyVulkanCommandBuffer = VK_NULL_HANDLE;
        }
    #endif

        delete m_familyQueues;
        m_familyQueues = nullptr;

        vkDestroyDevice(m_logicalDevice, nullptr);
        m_logicalDevice = VK_NULL_HANDLE;
    }

    Device* Device::Create(EvoDeviceCreateInfo info) {
        EVK_TRACY_ZONE;
        VK_GRAPH("Device::Create() : creating vulkan device...");

        const VkPhysicalDevice physicalDevice = Details::SelectPhysicalDevice(info);
        if (physicalDevice == VK_NULL_HANDLE) {
            VK_ERROR("Device::Create() : not found suitable device!");
            return nullptr;
        }

        const SR_UTILS_NS::String deviceName = Tools::GetDeviceName(physicalDevice);
        VK_LOG("Device::Create() : choosing \"{}\" device.", deviceName);

        if (deviceName.contains("llvmpipe")) {
            VK_WARN("Device::Create() : llvmpipe is chosen!"
                "\n\tMake sure you have proper video drivers installed and that your GPU supports Vulkan!"
            );
        }

        const auto supportedExtensions = Tools::GetSupportedDeviceExtensions(physicalDevice);

        SR_UTILS_NS::String supportedExtensionsLog;
        for (auto&& extension : supportedExtensions) {
            supportedExtensionsLog.append("\n\t").append(extension.extensionName);
        }
        VK_LOG("Device::Create() : {} supported device extensions:{}", supportedExtensions.size(), supportedExtensionsLog);

        if (!Tools::IsExtensionSupported(supportedExtensions, VK_KHR_SWAPCHAIN_EXTENSION_NAME)) {
            VK_ERROR("Device::Create() : device doesn't support extension \"{}\", rendering impossible!", VK_KHR_SWAPCHAIN_EXTENSION_NAME);
            return nullptr;
        }
        info.extensions.emplace_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);

        const bool isDeviceFaultSupported = Tools::IsExtensionSupported(supportedExtensions, VK_EXT_DEVICE_FAULT_EXTENSION_NAME);
        if (isDeviceFaultSupported) {
            info.extensions.emplace_back(VK_EXT_DEVICE_FAULT_EXTENSION_NAME);
        }

        const bool isShaderViewportIndexLayerSupported = Details::IsShaderViewportIndexLayerSupported(physicalDevice);

        const bool isRayTracingSupported = Tools::IsExtensionSupported(supportedExtensions, VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME);
        if (info.rayTracing && isRayTracingSupported) {
            info.extensions.emplace_back(VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME);
            info.extensions.emplace_back(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME);
            info.extensions.emplace_back(VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME);
        }

        const bool isDynamicRenderingSupported = Tools::IsExtensionSupported(supportedExtensions, VK_KHR_DYNAMIC_RENDERING_EXTENSION_NAME);
        if (info.dynamicRendering && isDynamicRenderingSupported) {
            info.extensions.emplace_back(VK_KHR_DYNAMIC_RENDERING_EXTENSION_NAME);
        }

        VK_LOG("Device::Create() : device features:"
            "\n\tDevice fault: {}"
            "\n\tShader viewport index and layer: {}"
            "\n\tRay tracing: {} (requested: {})"
            "\n\tDynamic rendering: {} (requested: {})",
            isDeviceFaultSupported,
            isShaderViewportIndexLayerSupported,
            isRayTracingSupported, info.rayTracing,
            isDynamicRenderingSupported, info.dynamicRendering
        );

        info.rayTracing &= isRayTracingSupported;
        info.dynamicRendering &= isDynamicRenderingSupported;

        auto&& pQueues = FamilyQueues::Find(physicalDevice, info.pSurface);
        if (!pQueues || !pQueues->IsComplete()) {
            VK_ERROR("Device::Create() : failed to find family queues!");
            delete pQueues;
            return nullptr;
        }

        const VkDevice logicalDevice = Tools::CreateLogicalDevice(
            physicalDevice,
            pQueues,
            info.extensions,
            info.validationLayers,
            info.dynamicRendering,
            isShaderViewportIndexLayerSupported,
            isDeviceFaultSupported
        );

        if (logicalDevice == VK_NULL_HANDLE) {
            VK_ERROR("Device::Create() : failed create logical device!");
            delete pQueues;
            return nullptr;
        }

        auto&& pDevice = new Device(info.pInstance, pQueues, physicalDevice, logicalDevice);
        pDevice->m_deviceName = deviceName;
        pDevice->m_shaderViewportIndexLayerSupported = isShaderViewportIndexLayerSupported;
        pDevice->m_deviceFaultExtensionSupported = isDeviceFaultSupported;

        if (!pDevice->Initialize(info)) {
            VK_ERROR("Device::Create() : failed to initialize device!");
            delete pDevice;
            return nullptr;
        }

        VK_LOG("Device::Create() : the device is successfully initialized!");

        return pDevice;
    }

    bool Device::Initialize(const EvoDeviceCreateInfo& info) {
        if (!m_familyQueues->Initialize(m_logicalDevice)) {
            VK_ERROR("Device::Initialize() : failed to initialize family queues!");
            return false;
        }

        if (!CreateTracyCommandBuffer()) {
            VK_ERROR("Device::Initialize() : failed to create Tracy command buffer!");
            return false;
        }

        m_rayTracingSupported = info.rayTracing;
        m_dynamicRenderingSupport = info.dynamicRendering;

        vkGetPhysicalDeviceFeatures(m_physicalDevice, &m_features);

        m_maxSamplerAnisotropy = Tools::GetDeviceProperties(m_physicalDevice).limits.maxSamplerAnisotropy;
        m_maxSampleCount = info.multisampling ? Tools::GetMaxUsableSampleCount(m_physicalDevice) : VK_SAMPLE_COUNT_1_BIT;

        m_depthFormat = FindDepthFormat();
        if (m_depthFormat == VK_FORMAT_UNDEFINED) {
            VK_ERROR("Device::Initialize() : could not find a supported depth format!");
            return false;
        }

        return true;
    }

    bool Device::CreateTracyCommandBuffer() {
    #if defined(EVO_VULKAN_TRACY_GPU_PROFILER)
        VkCommandPoolCreateInfo poolCreateInfo = {};
        poolCreateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        poolCreateInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        poolCreateInfo.queueFamilyIndex = static_cast<uint32_t>(m_familyQueues->GetGraphicsIndex());

        if (vkCreateCommandPool(m_logicalDevice, &poolCreateInfo, nullptr, &m_tracyVulkanCommandPool) != VK_SUCCESS) {
            VK_ERROR("Device::CreateTracyCommandBuffer() : failed to create command pool!");
            return false;
        }

        m_tracyVulkanCommandBuffer = Tools::AllocateCommandBuffer(
            m_logicalDevice,
            Tools::Initializers::CommandBufferAllocateInfo(m_tracyVulkanCommandPool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1)
        );

        return m_tracyVulkanCommandBuffer != VK_NULL_HANDLE;
    #else
        return true;
    #endif
    }

    bool Device::IsReady() const {
        return m_logicalDevice && m_physicalDevice && m_familyQueues && m_familyQueues->IsReady();
    }

    uint8_t Device::GetMSAASamplesCount() const {
        return static_cast<uint8_t>(Tools::Convert::SampleCountToInt(m_maxSampleCount));
    }

    bool Device::IsSupportLinearBlitting(VkFormat imageFormat) const {
        EVK_TRACY_ZONE;

        VkFormatProperties formatProperties = {};
        vkGetPhysicalDeviceFormatProperties(m_physicalDevice, imageFormat, &formatProperties);

        return (formatProperties.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT) != 0;
    }

    VkFormat Device::FindDepthFormat() const {
        for (const auto format : {
            VK_FORMAT_D32_SFLOAT_S8_UINT,
            VK_FORMAT_D32_SFLOAT,
            VK_FORMAT_D24_UNORM_S8_UINT,
            VK_FORMAT_D16_UNORM_S8_UINT,
            VK_FORMAT_D16_UNORM
        }) {
            VkFormatProperties formatProperties = {};
            vkGetPhysicalDeviceFormatProperties(m_physicalDevice, format, &formatProperties);
            if (formatProperties.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) {
                return format;
            }
        }
        return VK_FORMAT_UNDEFINED;
    }

    void Device::WaitGraphicsQueueIdle() const {
        EVK_TRACY_ZONE;
        vkQueueWaitIdle(m_familyQueues->GetGraphicsQueue());
    }

    void Device::WaitQueuesIdle() const {
        EVK_TRACY_ZONE;

        for (const auto queue : { m_familyQueues->GetGraphicsQueue(), m_familyQueues->GetComputeQueue(), m_familyQueues->GetPresentQueue() }) {
            if (queue) {
                vkQueueWaitIdle(queue);
            }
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
            VK_ERROR("Device::WaitForFence() : GPU does not respond for {} seconds!", FenceTimeoutSeconds);
        }
        else {
            VK_ERROR("Device::WaitForFence() : failed to wait for fence! Reason: {}", Tools::Convert::result_to_description(result));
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

        if (m_deviceFaultExtensionSupported) {
            LogDeviceFault();
        }
        else {
            VK_LOG("Device::OnDeviceLost() : device fault extension is not supported, cannot get device fault info!");
        }
    }

    void Device::LogDeviceFault() const {
        const auto pGetDeviceFaultInfo = reinterpret_cast<PFN_vkGetDeviceFaultInfoEXT>(vkGetDeviceProcAddr(m_logicalDevice, "vkGetDeviceFaultInfoEXT"));
        if (!pGetDeviceFaultInfo) {
            VK_ERROR("Device::LogDeviceFault() : failed to get vkGetDeviceFaultInfoEXT function pointer!");
            return;
        }

        VkDeviceFaultCountsEXT faultCounts = {};
        faultCounts.sType = VK_STRUCTURE_TYPE_DEVICE_FAULT_COUNTS_EXT;

        VkResult result = pGetDeviceFaultInfo(m_logicalDevice, &faultCounts, nullptr);
        if (result != VK_SUCCESS) {
            VK_ERROR("Device::LogDeviceFault() : failed to get device fault counts! Reason: {}", Tools::Convert::result_to_description(result));
            return;
        }

        SR_UTILS_NS::Vector<VkDeviceFaultAddressInfoEXT> addressInfos(faultCounts.addressInfoCount);
        SR_UTILS_NS::Vector<VkDeviceFaultVendorInfoEXT> vendorInfos(faultCounts.vendorInfoCount);

        /// the vendor binary is not requested
        faultCounts.vendorBinarySize = 0;

        VkDeviceFaultInfoEXT faultInfo = {};
        faultInfo.sType = VK_STRUCTURE_TYPE_DEVICE_FAULT_INFO_EXT;
        faultInfo.pAddressInfos = addressInfos.empty() ? nullptr : addressInfos.data();
        faultInfo.pVendorInfos = vendorInfos.empty() ? nullptr : vendorInfos.data();

        result = pGetDeviceFaultInfo(m_logicalDevice, &faultCounts, &faultInfo);
        if (result != VK_SUCCESS && result != VK_INCOMPLETE) {
            VK_ERROR("Device::LogDeviceFault() : failed to get device fault info! Reason: {}", Tools::Convert::result_to_description(result));
            return;
        }

        SR_UTILS_NS::String message;
        for (auto&& addressInfo : addressInfos) {
            message += SR_FORMAT("\n\tAddress type: {}, reported address: {}, precision: {}",
                Tools::Convert::address_type_to_string(addressInfo.addressType),
                Details::AddressToString(addressInfo.reportedAddress),
                addressInfo.addressPrecision
            );
        }
        for (auto&& vendorInfo : vendorInfos) {
            message += SR_FORMAT("\n\tVendor: {}, fault code: {}, fault data: {}",
                static_cast<const char*>(vendorInfo.description),
                Details::AddressToString(vendorInfo.vendorFaultCode),
                Details::AddressToString(vendorInfo.vendorFaultData)
            );
        }

        VK_ERROR("Device::LogDeviceFault() : {}{}", static_cast<const char*>(faultInfo.description), message);
    }

    void Device::SimulateDeviceLost() const {
        VK_ERROR("Device::SimulateDeviceLost() : imitating device lost!");

        WaitQueuesIdle();

        /// #version 450
        /// void main() { while(true) {} }
        static constexpr uint32_t shaderCode[] = {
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

        VkCommandPoolCreateInfo poolCreateInfo = {};
        poolCreateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        poolCreateInfo.queueFamilyIndex = m_familyQueues->GetGraphicsIndex();
        VkCommandPool commandPool = VK_NULL_HANDLE;
        vkCreateCommandPool(m_logicalDevice, &poolCreateInfo, nullptr, &commandPool);

        const VkCommandBuffer commandBuffer = Tools::AllocateCommandBuffer(
            m_logicalDevice,
            Tools::Initializers::CommandBufferAllocateInfo(commandPool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1)
        );

        VkShaderModuleCreateInfo moduleCreateInfo = {};
        moduleCreateInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        moduleCreateInfo.codeSize = sizeof(shaderCode);
        moduleCreateInfo.pCode = shaderCode;
        VkShaderModule shaderModule = VK_NULL_HANDLE;
        vkCreateShaderModule(m_logicalDevice, &moduleCreateInfo, nullptr, &shaderModule);

        VkPipelineLayoutCreateInfo layoutCreateInfo = {};
        layoutCreateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
        vkCreatePipelineLayout(m_logicalDevice, &layoutCreateInfo, nullptr, &pipelineLayout);

        VkComputePipelineCreateInfo pipelineCreateInfo = Tools::Initializers::ComputePipelineCreateInfo(pipelineLayout);
        pipelineCreateInfo.stage = Tools::Initializers::PipelineShaderStageCreateInfo(shaderModule, VK_SHADER_STAGE_COMPUTE_BIT);
        VkPipeline pipeline = VK_NULL_HANDLE;
        vkCreateComputePipelines(m_logicalDevice, VK_NULL_HANDLE, 1, &pipelineCreateInfo, nullptr, &pipeline);

        const VkCommandBufferBeginInfo beginInfo = Tools::Initializers::CommandBufferBeginInfo();
        vkBeginCommandBuffer(commandBuffer, &beginInfo);
        vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
        vkCmdDispatch(commandBuffer, 1024, 1024, 1);
        vkEndCommandBuffer(commandBuffer);

        VkFence fence = Tools::CreateVulkanFence(m_logicalDevice, 0);

        VkSubmitInfo submitInfo = Tools::Initializers::SubmitInfo();
        submitInfo.commandBufferCount = 1;
        submitInfo.pCommandBuffers = &commandBuffer;
        vkQueueSubmit(m_familyQueues->GetGraphicsQueue(), 1, &submitInfo, fence);

        const VkResult result = vkWaitForFences(m_logicalDevice, 1, &fence, VK_TRUE, UINT64_MAX);
        if (result == VK_ERROR_DEVICE_LOST) {
            VK_ERROR("Device::SimulateDeviceLost() : device lost detected as expected!");
            OnDeviceLost();
        }
        else {
            VK_ERROR("Device::SimulateDeviceLost() : expected device lost, but got: {}", Tools::Convert::result_to_description(result));
        }

        Tools::DestroyVulkanFence(m_logicalDevice, &fence);
        vkDestroyPipeline(m_logicalDevice, pipeline, nullptr);
        vkDestroyPipelineLayout(m_logicalDevice, pipelineLayout, nullptr);
        vkDestroyShaderModule(m_logicalDevice, shaderModule, nullptr);
        vkDestroyCommandPool(m_logicalDevice, commandPool, nullptr);
    }
}
