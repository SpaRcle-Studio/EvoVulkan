//
// Created by Nikita on 03.05.2021.
//

#include <EvoVulkan/Types/CmdBuffer.h>

#include <EvoVulkan/Tools/VulkanTools.h>
#include <EvoVulkan/Types/Device.h>
#include <EvoVulkan/Types/CmdPool.h>

namespace EvoVulkan::Types {
    CmdBuffer::~CmdBuffer() {
        if (m_buffer) {
            vkFreeCommandBuffers(*m_device, *m_cmdPool, 1, &m_buffer);
            m_buffer = VK_NULL_HANDLE;
        }
    }

    CmdBuffer* CmdBuffer::Create(const Device* pDevice, const CmdPool* pCmdPool, VkCommandBufferLevel level) {
        EVK_TRACY_ZONE;

        const VkCommandBuffer commandBuffer = Tools::AllocateCommandBuffer(*pDevice, Tools::Initializers::CommandBufferAllocateInfo(*pCmdPool, level, 1));
        if (commandBuffer == VK_NULL_HANDLE) {
            VK_ERROR("CmdBuffer::Create() : failed to allocate vulkan command buffer!");
            return nullptr;
        }

        auto&& pBuffer = new CmdBuffer();
        pBuffer->m_device = pDevice;
        pBuffer->m_cmdPool = pCmdPool;
        pBuffer->m_buffer = commandBuffer;

        return pBuffer;
    }

    bool CmdBuffer::IsReady() const {
        return m_buffer != VK_NULL_HANDLE && m_cmdPool && m_device && m_device->IsReady();
    }

    bool CmdBuffer::Begin(VkCommandBufferUsageFlags usage) {
        EVK_TRACY_ZONE;

        if (m_isBegin) {
            VK_HALT("CmdBuffer::Begin() : command buffer already begun!");
            return false;
        }

        if (!IsReady()) {
            VK_ERROR("CmdBuffer::Begin() : command buffer isn't ready!");
            return false;
        }

        VkCommandBufferBeginInfo beginInfo = Tools::Initializers::CommandBufferBeginInfo();
        beginInfo.flags = usage;

        if (const VkResult result = vkBeginCommandBuffer(m_buffer, &beginInfo); result != VK_SUCCESS) {
            VK_ERROR("CmdBuffer::Begin() : failed to begin command buffer! Reason: {}", Tools::Convert::result_to_description(result));
            return false;
        }

        m_isBegin = true;

        return true;
    }

    bool CmdBuffer::End() {
        EVK_TRACY_ZONE;

        if (!m_isBegin) {
            return false;
        }
        m_isBegin = false;

        if (const VkResult result = vkEndCommandBuffer(m_buffer); result != VK_SUCCESS) {
            VK_ERROR("CmdBuffer::End() : failed to end command buffer! Reason: {}", Tools::Convert::result_to_description(result));
            return false;
        }

        return true;
    }
}
