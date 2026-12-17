//
// Created by Nikita on 12.04.2021.
//

#ifndef EVOVULKAN_DEVICE_H
#define EVOVULKAN_DEVICE_H

#include <EvoVulkan/Memory/Allocator.h>

#include <EvoVulkan/Tools/VulkanHelper.h>
#include <EvoVulkan/Types/FamilyQueues.h>
#include <EvoVulkan/Types/Instance.h>

namespace EvoVulkan::Types {
    struct EvoDeviceCreateInfo {
        Instance* pInstance = nullptr;
        const Surface* pSurface = nullptr;
        SR_UTILS_NS::Vector<const char*> extensions;
        SR_UTILS_NS::Vector<const char*> validationLayers;
        bool dynamicRendering = false;
        bool rayTracing = false;
        bool multisampling = false;
    };

    class DLL_EVK_EXPORT Device : public Tools::NonCopyable {
    private:
        Device(Instance* pInstance, FamilyQueues* pQueues, VkPhysicalDevice physicalDevice, VkDevice logicalDevice);

    public:
        ~Device() override;

        static Device* Create(EvoDeviceCreateInfo info);

        operator VkDevice() const { return m_logicalDevice; }
        operator VkPhysicalDevice() const { return m_physicalDevice; }

    public:
        EVK_NODISCARD const SR_UTILS_NS::String& GetName() const noexcept { return m_deviceName; }
        EVK_NODISCARD Instance* GetInstance() const { return m_instance; }
        EVK_NODISCARD FamilyQueues* GetQueues() const { return m_familyQueues; }
        EVK_NODISCARD const VkPhysicalDeviceFeatures& GetFeatures() const noexcept { return m_features; }
        EVK_NODISCARD VkFormat GetDepthFormat() const noexcept { return m_depthFormat; }

        EVK_NODISCARD bool SamplerAnisotropyEnabled() const noexcept { return m_features.samplerAnisotropy == VK_TRUE; }
        EVK_NODISCARD float_t GetMaxSamplerAnisotropy() const noexcept { return m_maxSamplerAnisotropy; }

        /// The most samples supported by the device, 1 - multisampling was not requested
        EVK_NODISCARD VkSampleCountFlagBits GetMSAASamples() const { return m_maxSampleCount; }
        EVK_NODISCARD uint8_t GetMSAASamplesCount() const;
        EVK_NODISCARD bool IsMultiSamplingEnabled() const noexcept { return m_maxSampleCount != VK_SAMPLE_COUNT_1_BIT; }

        EVK_NODISCARD bool IsReady() const;
        EVK_NODISCARD bool IsRayTracingSupported() const noexcept { return m_rayTracingSupported; }
        EVK_NODISCARD bool IsDynamicRenderingSupported() const noexcept { return m_dynamicRenderingSupport; }
        EVK_NODISCARD bool IsShaderViewportIndexLayerSupported() const noexcept { return m_shaderViewportIndexLayerSupported; }
        EVK_NODISCARD bool IsSupportLinearBlitting(VkFormat imageFormat) const;
        EVK_NODISCARD bool IsValidationEnabled() const noexcept { return m_instance->IsValidationEnabled(); }
    #if defined(EVO_VULKAN_TRACY_GPU_PROFILER)
        EVK_NODISCARD VkCommandBuffer GetTracyVulkanCommandBuffer() const { return m_tracyVulkanCommandBuffer; }
    #endif

        void WaitQueuesIdle() const;
        void WaitGraphicsQueueIdle() const;
        /// false - устройство потеряно или GPU не ответил за FenceTimeoutSeconds (IsLost станет true)
        bool WaitForFence(const VkFence& fence) const;
        EVK_NODISCARD bool IsLost() const noexcept { return m_isLost; }
        void OnDeviceLost() const;
        void SimulateDeviceLost() const;

    private:
        bool Initialize(const EvoDeviceCreateInfo& info);
        bool CreateTracyCommandBuffer();
        EVK_NODISCARD VkFormat FindDepthFormat() const;
        void LogDeviceFault() const;

    private:
        Instance* m_instance = nullptr;
        FamilyQueues* m_familyQueues = nullptr;

        VkPhysicalDevice m_physicalDevice = VK_NULL_HANDLE;
        VkDevice m_logicalDevice = VK_NULL_HANDLE;
    #if defined(EVO_VULKAN_TRACY_GPU_PROFILER)
        VkCommandPool m_tracyVulkanCommandPool = VK_NULL_HANDLE;
        VkCommandBuffer m_tracyVulkanCommandBuffer = VK_NULL_HANDLE;
    #endif

        SR_UTILS_NS::String m_deviceName = "Unknown";

        VkPhysicalDeviceFeatures m_features = { };
        VkFormat m_depthFormat = VK_FORMAT_UNDEFINED;
        float_t m_maxSamplerAnisotropy = 0.f;
        VkSampleCountFlagBits m_maxSampleCount = VK_SAMPLE_COUNT_1_BIT;

        bool m_rayTracingSupported = false;
        bool m_shaderViewportIndexLayerSupported = false;
        bool m_deviceFaultExtensionSupported = false;
        bool m_dynamicRenderingSupport = false;

        static constexpr uint32_t FenceTimeoutSeconds = 10;
        mutable bool m_isLost = false;

    };
}

#endif //EVOVULKAN_DEVICE_H
