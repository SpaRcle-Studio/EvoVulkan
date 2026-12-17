//
// Created by Monika on 23.06.2022.
//

#include <EvoVulkan/Types/DescriptorPool.h>
#include <EvoVulkan/Types/Device.h>

namespace EvoVulkan::Types {
    namespace Details {
        struct DescriptorPoolRatio {
            VkDescriptorType type;
            /// the least number of descriptors for one set
            float_t multiplier;
        };

        static constexpr std::array DescriptorPoolRatios = {
            DescriptorPoolRatio { VK_DESCRIPTOR_TYPE_SAMPLER, 0.5f },
            DescriptorPoolRatio { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 4.f },
            DescriptorPoolRatio { VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 4.f },
            DescriptorPoolRatio { VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1.f },
            DescriptorPoolRatio { VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER, 1.f },
            DescriptorPoolRatio { VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER, 1.f },
            DescriptorPoolRatio { VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, 1.f },
            DescriptorPoolRatio { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 4.f },
            DescriptorPoolRatio { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 2.f },
            DescriptorPoolRatio { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1.f },
            DescriptorPoolRatio { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, 1.f },
            DescriptorPoolRatio { VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT, 0.5f }
        };
    }

    DescriptorPool::~DescriptorPool() {
        if (m_pool != VK_NULL_HANDLE) {
            vkDestroyDescriptorPool(*m_pDevice, m_pool, nullptr);
            m_pool = VK_NULL_HANDLE;
        }
    }

    DescriptorPool* DescriptorPool::Create(const Device* pDevice, uint32_t maxSets, VkDescriptorSetLayout layout, const RequestTypes& requestTypes) {
        if (requestTypes.empty()) {
            VK_ERROR("DescriptorPool::Create() : request types is empty!");
            return nullptr;
        }

        auto&& pPool = new DescriptorPool(maxSets);
        pPool->m_layout = layout;
        pPool->m_pDevice = pDevice;
        pPool->m_requestTypes = requestTypes;

        if (!pPool->Initialize()) {
            VK_ERROR("DescriptorPool::Create() : failed to initialize descriptor pool!");
            delete pPool;
            return nullptr;
        }

        return pPool;
    }

    bool DescriptorPool::Initialize() {
        EVK_TRACY_ZONE;

        SR_UTILS_NS::Vector<VkDescriptorPoolSize> sizes;
        for (auto&& ratio : Details::DescriptorPoolRatios) {
            uint32_t perSet = 0;
            for (auto&& requestType : m_requestTypes) {
                if (requestType == ratio.type) {
                    ++perSet;
                }
            }

            if (perSet > 0) {
                const float_t descriptorsPerSet = EVK_MAX(ratio.multiplier, static_cast<float_t>(perSet));
                sizes.push_back(VkDescriptorPoolSize { ratio.type, static_cast<uint32_t>(descriptorsPerSet * static_cast<float_t>(m_maxSets)) });
            }
        }

        auto&& createInfo = Tools::Initializers::DescriptorPoolCreateInfo(static_cast<uint32_t>(sizes.size()), sizes.data(), m_maxSets);
        /// descriptor sets are freed one by one
        createInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;

        VkResult result = VK_SUCCESS;
        {
            EVK_TRACY_ZONE_N("vkCreateDescriptorPool");
            result = vkCreateDescriptorPool(*m_pDevice, &createInfo, nullptr, &m_pool);
        }

        if (result != VK_SUCCESS) {
            VK_ERROR("DescriptorPool::Initialize() : failed to create vulkan descriptor pool! Reason: {}", Tools::Convert::result_to_description(result));
            return false;
        }

        if (m_pDevice->IsValidationEnabled()) {
            SR_UTILS_NS::String sizesLog;
            for (auto&& size : sizes) {
                sizesLog += SR_FORMAT("\n\t* {}: {}", Tools::Convert::DescriptorTypeToString(size.type), size.descriptorCount);
            }
            VK_LOG("DescriptorPool::Initialize() : descriptor pool {} created successfully! Sizes:{}", static_cast<const void*>(m_pool), sizesLog);
        }

        return true;
    }

    VkResult DescriptorPool::Free(VkDescriptorSet set) {
        if (m_used != 0) {
            --m_used;
            m_outOfMemory = false;
        }
        else {
            VK_HALT("DescriptorPool::Free() : usage count is zero!");
        }

        return vkFreeDescriptorSets(*m_pDevice, m_pool, 1, &set);
    }

    SR_UTILS_NS::Pair<VkResult, DescriptorSet> DescriptorPool::Allocate() {
        const auto allocateInfo = Tools::Initializers::DescriptorSetAllocateInfo(m_pool, &m_layout, 1);

        VkDescriptorSet descriptorSet = VK_NULL_HANDLE;
        const VkResult result = vkAllocateDescriptorSets(*m_pDevice, &allocateInfo, &descriptorSet);

        if (result != VK_SUCCESS) {
            m_outOfMemory |= result == VK_ERROR_FRAGMENTED_POOL || result == VK_ERROR_OUT_OF_POOL_MEMORY;
            return { result, DescriptorSet() };
        }

        ++m_used;

        return { result, DescriptorSet(descriptorSet, m_layout, this) };
    }
}
