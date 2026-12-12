//
// Created by Nikita on 12.04.2021.
//

#ifndef EVOVULKAN_DEVICE_H
#define EVOVULKAN_DEVICE_H

#include <EvoVulkan/Memory/Allocator.h>

#include <EvoVulkan/Types/SwapChainSupportDetails.h>
#include <EvoVulkan/Tools/VulkanHelper.h>
#include <EvoVulkan/Types/FamilyQueues.h>
#include <EvoVulkan/Types/Instance.h>

#include <EvoVulkan/Tools/NonCopyable.h>

namespace EvoVulkan::Memory {
    class Allocator;
}

namespace EvoVulkan::Types {
    class Device;
    class FamilyQueues;

    struct EvoDeviceCreateInfo {
        Instance* pInstance = nullptr;
        const Surface* pSurface = nullptr;
        std::vector<const char*> extensions;
        std::vector<const char*> validationLayers;
        bool enableSampleShading = false;
        bool dynamicRendering = false;
        bool rayTracing = false;
        bool multisampling = false;
        uint32_t sampleCount = 0;
    };

    class DLL_EVK_EXPORT Device : public Tools::NonCopyable {
    private:
        Device(Instance* pInstance, FamilyQueues* pQueues, VkPhysicalDevice physicalDevice, VkDevice logicalDevice);

    public:
        ~Device() override;

        EVK_MAYBE_UNUSED static Types::Device* Create(EvoDeviceCreateInfo info);

        operator VkDevice()         const { return m_logicalDevice;  }
        operator VkPhysicalDevice() const { return m_physicalDevice; }

    public:
        EVK_NODISCARD EVK_INLINE std::string GetName() const noexcept { return m_deviceName; }
        EVK_NODISCARD EVK_INLINE bool SamplerAnisotropyEnabled() const noexcept { return m_enableSamplerAnisotropy; }
        EVK_NODISCARD EVK_INLINE float GetMaxSamplerAnisotropy() const noexcept { return m_maxSamplerAnisotropy;    }
        EVK_NODISCARD EVK_INLINE bool IsMultiSamplingEnabled() const noexcept { return m_maxCountMSAASamples != VK_SAMPLE_COUNT_1_BIT;  }
        EVK_NODISCARD EVK_INLINE Instance* GetInstance() const { return m_instance; }
        EVK_NODISCARD EVK_INLINE VkSampleCountFlagBits GetMSAASamples() const { return (VkSampleCountFlagBits)m_maxCountMSAASamples; }
        EVK_NODISCARD EVK_INLINE VkPhysicalDeviceMemoryProperties GetMemoryProperties() const { return m_memoryProperties; }

        EVK_NODISCARD VkFormat GetDepthFormat() const;
        EVK_NODISCARD uint8_t GetMSAASamplesCount() const;
        EVK_NODISCARD FamilyQueues* GetQueues() const;
        EVK_NODISCARD bool IsRayTracingSupported() const noexcept { return m_rayTracingSupported; }
        EVK_NODISCARD bool IsDynamicRenderingSupported() const noexcept { return m_dynamicRenderingSupport; }
        EVK_NODISCARD bool IsReady() const;
        EVK_NODISCARD bool IsExtensionSupported(const std::string& extension) const;
        EVK_NODISCARD bool IsSupportLinearBlitting(const VkFormat& imageFormat) const;
        EVK_NODISCARD bool IsShaderViewportIndexLayerSupported() const noexcept { return m_shaderViewportIndexLayerSupported; }
        EVK_NODISCARD const VkPhysicalDeviceFeatures& GetFeatures() const noexcept { return m_deviceFeatures2.features; }
        EVK_NODISCARD bool IsValidationEnabled() const noexcept { return m_instance->IsValidationEnabled(); }
        EVK_NODISCARD VkCommandPool CreateCommandPool(VkCommandPoolCreateFlags flagBits) const;
	#if defined(EVO_VULKAN_TRACY_GPU_PROFILER)
        EVK_NODISCARD VkCommandBuffer GetTracyVulkanCommandBuffer() const { return m_tracyVulkanCommandBuffer; }
	#endif
        uint32_t GetMemoryType(uint32_t typeBits, VkMemoryPropertyFlags properties, VkBool32 *memTypeFound = nullptr) const;

        void WaitQueuesIdle() const;
        void WaitGraphicsQueueIdle() const;
        /// false - устройство потеряно или GPU не ответил за FenceTimeoutSeconds (IsLost станет true)
        bool WaitForFence(const VkFence& fence) const;
        EVK_NODISCARD bool IsLost() const noexcept { return m_isLost; }
        void OnDeviceLost() const;
        void SimulateDeviceLost() const;

    private:
        bool Initialize(bool enableSampleShading, bool multisampling, uint32_t sampleCount);
        void CheckRayTracing(bool isRequested);

    private:
        FamilyQueues*                    m_familyQueues            = nullptr;

        VkPhysicalDevice                 m_physicalDevice          = VK_NULL_HANDLE;
        VkDevice                         m_logicalDevice           = VK_NULL_HANDLE;
	#if defined(EVO_VULKAN_TRACY_GPU_PROFILER)
        VkCommandPool                    m_tracyVulkanCommandPool   = VK_NULL_HANDLE;
        VkCommandBuffer                  m_tracyVulkanCommandBuffer = VK_NULL_HANDLE;
	#endif
        Types::Instance*                 m_instance                = nullptr;

        bool                             m_enableSamplerAnisotropy = false;
        float_t                          m_maxSamplerAnisotropy    = 0.f;

        VkPhysicalDeviceMemoryProperties m_memoryProperties        = { };
        VkPhysicalDeviceRayTracingPipelinePropertiesKHR m_RTProps  = { };

        std::string                      m_deviceName              = "Unknown";

        /// don't use for VkAttachmentDescription
        /// for multisampling.rasterizationSamples and images
        VkSampleCountFlagBits            m_maxCountMSAASamples     = VK_SAMPLE_COUNT_1_BIT;

        VkPhysicalDeviceFeatures2        m_deviceFeatures2 = {};

        /// for deviceFeatures and multisampling
        bool m_enableSampleShading     = false;
        bool m_multisampling           = false;
        bool m_rayTracingSupported     = false;
        bool m_shaderViewportIndexLayerSupported = false;
        bool m_deviceFaultExtensionSupported = false;
        bool m_dynamicRenderingSupport = false;

        static constexpr uint32_t FenceTimeoutSeconds = 10;
        mutable bool m_isLost = false;

    };
}

#endif //EVOVULKAN_DEVICE_H
