//
// Created by Nikita on 02.05.2021.
//

#include <EvoVulkan/Types/CmdPool.h>

#include <EvoVulkan/Types/Device.h>
#include <EvoVulkan/Tools/VulkanDebug.h>
#include <EvoVulkan/Tools/VulkanConverter.h>

namespace EvoVulkan::Types {
    CmdPool::~CmdPool() {
        VK_LOG("CmdPool::Destroy() : destroy command pool {}...", static_cast<const void*>(m_pool));

        if (m_pool) {
            vkDestroyCommandPool(*m_device, m_pool, nullptr);
            m_pool = VK_NULL_HANDLE;
        }
    }

    bool CmdPool::IsReady() const {
        return m_device && m_pool != VK_NULL_HANDLE;
    }

    CmdPool* CmdPool::Create(Device* pDevice, uint32_t queueFamilyIndex, bool allowResetBuffers) {
        VK_GRAPH("CmdPool::Create() : creating vulkan command pool...");

        if (!pDevice->IsReady()) {
            VK_ERROR("CmdPool::Create() : device isn't ready!");
            return nullptr;
        }

        VkCommandPoolCreateInfo createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        createInfo.queueFamilyIndex = queueFamilyIndex;
        createInfo.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
        if (allowResetBuffers) {
            createInfo.flags |= VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        }

        VkCommandPool pool = VK_NULL_HANDLE;
        const VkResult result = vkCreateCommandPool(*pDevice, &createInfo, nullptr, &pool);
        if (result != VK_SUCCESS) {
            VK_ERROR("CmdPool::Create() : failed to create command pool! Reason: {}", Tools::Convert::result_to_description(result));
            return nullptr;
        }

        auto&& pCmdPool = new CmdPool();
        pCmdPool->m_pool = pool;
        pCmdPool->m_device = pDevice;

        return pCmdPool;
    }
}
