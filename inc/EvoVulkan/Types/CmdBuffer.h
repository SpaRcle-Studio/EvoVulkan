//
// Created by Nikita on 03.05.2021.
//

#ifndef EVOVULKAN_CMDBUFFER_H
#define EVOVULKAN_CMDBUFFER_H

#include <EvoVulkan/Types/Base/VulkanObject.h>

namespace EvoVulkan::Types {
    class CmdPool;
    class Device;

    class DLL_EVK_EXPORT CmdBuffer : public IVkObject {
    private:
        CmdBuffer() = default;

    public:
        ~CmdBuffer() override;

        operator VkCommandBuffer() const { return m_buffer; }

    public:
        static CmdBuffer* Create(const Device* pDevice, const CmdPool* pCmdPool, VkCommandBufferLevel level);

    public:
        bool Begin(VkCommandBufferUsageFlags usage);
        bool End();

        EVK_NODISCARD bool IsReady() const override;
        EVK_NODISCARD VkCommandBuffer* GetCmdRef() { return &m_buffer; }

    private:
        bool m_isBegin = false;
        VkCommandBuffer m_buffer = VK_NULL_HANDLE;
        const Device* m_device = nullptr;
        const CmdPool* m_cmdPool = nullptr;

    };
}

#endif //EVOVULKAN_CMDBUFFER_H
