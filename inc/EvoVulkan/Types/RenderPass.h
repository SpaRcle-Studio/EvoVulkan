//
// Created by Nikita on 24.05.2021.
//

#ifndef EVOVULKAN_RENDERPASS_H
#define EVOVULKAN_RENDERPASS_H

#include <EvoVulkan/Tools/VulkanHelper.h>
#include <EvoVulkan/Types/Swapchain.h>
#include <EvoVulkan/Types/Device.h>

namespace EvoVulkan::Types {
    struct RenderPass {
        VkRenderPass m_self = VK_NULL_HANDLE;
        uint32_t m_countAttachments = 0;
        uint32_t m_countColorAttach = 0;

        EVK_NODISCARD bool IsReady() const noexcept { return m_countAttachments > 0 && m_self != VK_NULL_HANDLE; }

        operator VkRenderPass() const { return m_self; }
    };

    void DestroyRenderPass(const Device* pDevice, RenderPass* pRenderPass);

    /// Pass that draws to the swapchain images: color, resolve (only with multisampling), depth
    RenderPass CreateSwapchainRenderPass(
        const Device* pDevice,
        const Swapchain* pSwapchain,
        uint8_t sampleCount,
        VkImageAspectFlags depthAspect,
        VkFormat depthFormat
    );

    /// Order of attachments: colors (with multisampling every color is followed by its resolve), depth, depth resolve
    RenderPass CreateRenderPass(
        const Device* pDevice,
        const SR_UTILS_NS::Vector<VkAttachmentDescription2>& attachments,
        uint8_t sampleCount,
        VkImageAspectFlags depthAspect,
        VkFormat depthFormat
    );
}

#endif //EVOVULKAN_RENDERPASS_H
