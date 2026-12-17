//
// Created by Nikita on 06.05.2021.
//

#include <EvoVulkan/DescriptorManager.h>
#include <EvoVulkan/Types/Device.h>
#include <EvoVulkan/Types/DescriptorPool.h>
#include <EvoVulkan/Tools/VulkanDebug.h>

namespace EvoVulkan::Core {
    DescriptorManager* DescriptorManager::Create(const Types::Device* pDevice) {
        auto&& pManager = new DescriptorManager();
        pManager->m_device = pDevice;
        return pManager;
    }

    Types::DescriptorSet DescriptorManager::AllocateDescriptorSet(VkDescriptorSetLayout layout, const RequestTypes& requestTypes) {
        EVK_TRACY_ZONE;

        if (auto&& pPool = FindDescriptorPool(layout, requestTypes)) {
            auto&& [result, descriptorSet] = pPool->Allocate();
            if (result == VK_SUCCESS) {
                return descriptorSet;
            }

            /// the driver may run out of the pool memory before maxSets is reached
            if (result != VK_ERROR_OUT_OF_POOL_MEMORY && result != VK_ERROR_FRAGMENTED_POOL) {
                VK_ERROR("DescriptorManager::AllocateDescriptorSet() : failed to allocate vulkan descriptor set!\n\tReason: {}\n\tDescription: {}",
                    Tools::Convert::result_to_string(result), Tools::Convert::result_to_description(result));
                return Types::DescriptorSet();
            }
        }

        auto&& pPool = AllocateDescriptorPool(layout, requestTypes);
        if (!pPool) {
            VK_ERROR("DescriptorManager::AllocateDescriptorSet() : failed to allocate descriptor pool!");
            return Types::DescriptorSet();
        }

        auto&& [result, descriptorSet] = pPool->Allocate();
        if (result != VK_SUCCESS) {
            VK_ERROR("DescriptorManager::AllocateDescriptorSet() : failed to allocate vulkan descriptor set from a new pool!\n\tReason: {}\n\tDescription: {}",
                Tools::Convert::result_to_string(result), Tools::Convert::result_to_description(result));
            return Types::DescriptorSet();
        }

        return descriptorSet;
    }

    bool DescriptorManager::FreeDescriptorSet(Types::DescriptorSet* pDescriptorSet) {
        if (!pDescriptorSet || !pDescriptorSet->Valid()) {
            VK_ERROR("DescriptorManager::FreeDescriptorSet() : descriptor set is nullptr!");
            return false;
        }

        Types::DescriptorPool* pPool = pDescriptorSet->pPool;

        if (pPool->GetLayout() != pDescriptorSet->layout) {
            VK_ERROR("DescriptorManager::FreeDescriptorSet() : layouts are different! Something went wrong!");
            return false;
        }

        if (pPool->Free(*pDescriptorSet) != VK_SUCCESS) {
            VK_ERROR("DescriptorManager::FreeDescriptorSet() : failed to free descriptor set!");
        }

        pDescriptorSet->Reset();

        if (pPool->GetUsageCount() == 0) {
            m_pools.erase(m_pools.find(pPool));
            delete pPool;
            VK_LOG("DescriptorManager::FreeDescriptorSet() : free empty descriptor pool. Total: {}", m_pools.size());
        }

        return true;
    }

    void DescriptorManager::Reset() {
        VK_INFO("DescriptorManager::Reset() : reset all descriptor pools!");

        for (auto&& pPool : m_pools) {
            delete pPool;
        }
        m_pools.clear();
    }

    void DescriptorManager::Free() {
        VK_LOG("DescriptorManager::Free() : free descriptor manager pointer...");

        for (auto&& pPool : m_pools) {
            VK_WARN("DescriptorManager::Free() : descriptor pool has not been freed! Descriptor sets: {}", pPool->GetUsageCount());
        }

        Reset();

        delete this;
    }

    Types::DescriptorPool* DescriptorManager::AllocateDescriptorPool(VkDescriptorSetLayout layout, const RequestTypes& requestTypes) {
        EVK_TRACY_ZONE;

        constexpr uint32_t maxSets = 1000;

        auto&& pPool = Types::DescriptorPool::Create(m_device, maxSets, layout, requestTypes);
        if (pPool) {
            m_pools.emplace_back(pPool);
        }

        return pPool;
    }

    Types::DescriptorPool* DescriptorManager::FindDescriptorPool(VkDescriptorSetLayout layout, const RequestTypes& requestTypes) const {
        EVK_TRACY_ZONE;

        for (auto&& pPool : m_pools) {
            if (!pPool->IsOutOfMemory() && layout == pPool->GetLayout() && pPool->Equal(requestTypes)) {
                return pPool;
            }
        }

        return nullptr;
    }
}
