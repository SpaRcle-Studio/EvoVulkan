//
// Created by Nikita on 03.05.2021.
//

#include <EvoVulkan/Types/CmdBuffer.h>

#include <EvoVulkan/Tools/VulkanTools.h>
#include <EvoVulkan/Types/Device.h>
#include <EvoVulkan/Types/CmdPool.h>

namespace EvoVulkan::Types {
    CmdBuffer::~CmdBuffer() {
        EVK_TRACY_ZONE;

        End();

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

    CmdBuffer* CmdBuffer::BeginSingleTime(const Device* pDevice, const CmdPool* pCmdPool) {
        EVK_TRACY_ZONE;

        auto&& pBuffer = Create(pDevice, pCmdPool, VK_COMMAND_BUFFER_LEVEL_PRIMARY);
        if (!pBuffer) {
            VK_ERROR("CmdBuffer::BeginSingleTime() : failed to create command buffer!");
            return nullptr;
        }

        pBuffer->m_singleTime = true;

        if (!pBuffer->Begin(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT)) {
            VK_ERROR("CmdBuffer::BeginSingleTime() : failed to begin command buffer!");
            delete pBuffer;
            return nullptr;
        }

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

        if (m_singleUsed && m_singleTime) {
            VK_HALT("CmdBuffer::Begin() : single time command buffer can be used only once!");
            return false;
        }
        m_singleUsed = true;

        if (!IsReady()) {
            VK_ERROR("CmdBuffer::Begin() : command buffer isn't ready!");
            return false;
        }

        VkCommandBufferBeginInfo beginInfo = Tools::Initializers::CommandBufferBeginInfo();
        beginInfo.flags = usage;

        if (vkBeginCommandBuffer(m_buffer, &beginInfo) != VK_SUCCESS) {
            VK_ERROR("CmdBuffer::Begin() : failed to begin command buffer!");
            return false;
        }

        m_isBegin = true;

        return true;
    }

    bool CmdBuffer::End(bool doExecute) {
        EVK_TRACY_ZONE;

        if (!m_isBegin) {
            return false;
        }
        m_isBegin = false;

        if (const VkResult result = vkEndCommandBuffer(m_buffer); result != VK_SUCCESS) {
            VK_ERROR("CmdBuffer::End() : failed to end command buffer! Reason: {}", Tools::Convert::result_to_description(result));
            return false;
        }

        if (!doExecute) {
            return true;
        }

        VkSubmitInfo submitInfo = Tools::Initializers::SubmitInfo();
        submitInfo.commandBufferCount = 1;
        submitInfo.pCommandBuffers = &m_buffer;

        VkResult result = VK_SUCCESS;
        {
            EVK_TRACY_ZONE_N("vkQueueSubmit");
            result = vkQueueSubmit(m_device->GetQueues()->GetGraphicsQueue(), 1, &submitInfo, VK_NULL_HANDLE);
        }

        if (result == VK_ERROR_DEVICE_LOST) {
            VK_ERROR("CmdBuffer::End() : device lost during queue submit!");
            m_device->OnDeviceLost();
            return false;
        }

        if (result != VK_SUCCESS) {
            VK_HALT("CmdBuffer::End() : failed to queue submit! Reason: {}", Tools::Convert::result_to_description(result));
            return false;
        }

        m_device->WaitGraphicsQueueIdle();

        return true;
    }
}
