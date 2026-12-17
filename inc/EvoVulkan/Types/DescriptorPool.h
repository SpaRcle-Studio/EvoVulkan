//
// Created by Monika on 23.06.2022.
//

#ifndef EVOVULKAN_DESCRIPTORPOOL_H
#define EVOVULKAN_DESCRIPTORPOOL_H

#include <EvoVulkan/Types/DescriptorSet.h>

namespace EvoVulkan::Types {
    class Device;

    class DLL_EVK_EXPORT DescriptorPool : public Tools::NonCopyable {
    public:
        /// Types of all descriptors of a set: a type is repeated as many times as there are descriptors of this type
        using RequestTypes = SR_UTILS_NS::Vector<VkDescriptorType>;

    private:
        explicit DescriptorPool(uint32_t maxSets)
            : m_maxSets(maxSets)
        { }

    public:
        ~DescriptorPool() override;

        operator VkDescriptorPool() const { return m_pool; }

    public:
        static DescriptorPool* Create(const Device* pDevice, uint32_t maxSets, VkDescriptorSetLayout layout, const RequestTypes& requestTypes);

    public:
        SR_UTILS_NS::Pair<VkResult, DescriptorSet> Allocate();
        VkResult Free(VkDescriptorSet set);

        EVK_NODISCARD bool Equal(const RequestTypes& requestTypes) const { return m_requestTypes == requestTypes; }
        EVK_NODISCARD bool IsOutOfMemory() const { return m_used >= m_maxSets || m_outOfMemory; }
        EVK_NODISCARD uint32_t GetUsageCount() const { return m_used; }
        EVK_NODISCARD VkDescriptorSetLayout GetLayout() const { return m_layout; }

    private:
        bool Initialize();

    private:
        RequestTypes m_requestTypes;

        /// not owned
        VkDescriptorSetLayout m_layout = VK_NULL_HANDLE;

        const Device* m_pDevice = nullptr;
        VkDescriptorPool m_pool = VK_NULL_HANDLE;

        uint32_t m_used = 0;
        const uint32_t m_maxSets = 0;
        bool m_outOfMemory = false;

    };
}

#endif //EVOVULKAN_DESCRIPTORPOOL_H
