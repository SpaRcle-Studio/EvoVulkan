//
// Created by Nikita on 06.05.2021.
//

#ifndef EVOVULKAN_DESCRIPTORMANAGER_H
#define EVOVULKAN_DESCRIPTORMANAGER_H

#include <EvoVulkan/Types/DescriptorPool.h>

namespace EvoVulkan::Types {
    class Device;
}

namespace EvoVulkan::Core {
    class DLL_EVK_EXPORT DescriptorManager : public Tools::NonCopyable {
        using RequestTypes = Types::DescriptorPool::RequestTypes;
    private:
        DescriptorManager() = default;
        ~DescriptorManager() override = default;

    public:
        static DescriptorManager* Create(const Types::Device* pDevice);

        void Free();
        void Reset();

        Types::DescriptorSet AllocateDescriptorSet(VkDescriptorSetLayout layout, const RequestTypes& requestTypes);
        bool FreeDescriptorSet(Types::DescriptorSet* pDescriptorSet);

    private:
        Types::DescriptorPool* AllocateDescriptorPool(VkDescriptorSetLayout layout, const RequestTypes& requestTypes);
        EVK_NODISCARD Types::DescriptorPool* FindDescriptorPool(VkDescriptorSetLayout layout, const RequestTypes& requestTypes) const;

    private:
        const Types::Device* m_device = nullptr;
        SR_UTILS_NS::Vector<Types::DescriptorPool*> m_pools;

    };
}

#endif //EVOVULKAN_DESCRIPTORMANAGER_H
