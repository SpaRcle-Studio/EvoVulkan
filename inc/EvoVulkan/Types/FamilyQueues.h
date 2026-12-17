//
// Created by Nikita on 12.04.2021.
//

#ifndef EVOVULKAN_FAMILYQUEUES_H
#define EVOVULKAN_FAMILYQUEUES_H

#include <EvoVulkan/Types/Base/VulkanObject.h>

namespace EvoVulkan::Types {
    class Surface;

    class DLL_EVK_EXPORT FamilyQueues : public IVkObject {
    private:
        FamilyQueues(VkPhysicalDevice physicalDevice, const Surface* pSurface);

    public:
        ~FamilyQueues() override;

        static FamilyQueues* Find(VkPhysicalDevice physicalDevice, const Surface* pSurface);

    public:
        EVK_NODISCARD bool Initialize(VkDevice logicalDevice);

        /// The transfer family is optional
        EVK_NODISCARD bool IsComplete() const override;
        EVK_NODISCARD bool IsReady() const override;

        EVK_NODISCARD VkQueue GetGraphicsQueue() const noexcept { return m_graphicsQueue; }
        EVK_NODISCARD VkQueue GetPresentQueue() const noexcept { return m_presentQueue; }
        EVK_NODISCARD VkQueue GetComputeQueue() const noexcept { return m_computeQueue; }

        EVK_NODISCARD int32_t GetPresentIndex() const noexcept { return m_presentQueueFamilyIndex; }
        EVK_NODISCARD int32_t GetGraphicsIndex() const noexcept { return m_graphicsQueueFamilyIndex; }
        EVK_NODISCARD int32_t GetComputeIndex() const noexcept { return m_computeQueueFamilyIndex; }
        EVK_NODISCARD int32_t GetTransferIndex() const noexcept { return m_transferQueueFamilyIndex; }

    private:
        bool FindIndices();

    private:
        VkPhysicalDevice m_physicalDevice = VK_NULL_HANDLE;
        const Surface* m_surface = nullptr;

        VkQueue m_presentQueue = VK_NULL_HANDLE;
        VkQueue m_graphicsQueue = VK_NULL_HANDLE;
        VkQueue m_computeQueue = VK_NULL_HANDLE;

        int32_t m_presentQueueFamilyIndex = SR_ID_INVALID;
        int32_t m_graphicsQueueFamilyIndex = SR_ID_INVALID;
        int32_t m_computeQueueFamilyIndex = SR_ID_INVALID;
        int32_t m_transferQueueFamilyIndex = SR_ID_INVALID;

    };
}

#endif //EVOVULKAN_FAMILYQUEUES_H
