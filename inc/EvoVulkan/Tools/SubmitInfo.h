//
// Created by Monika on 19.07.2023.
//

#ifndef SR_ENGINE_SUBMITINFO_H
#define SR_ENGINE_SUBMITINFO_H

#include <EvoVulkan/Tools/VulkanInitializers.h>

namespace EvoVulkan {
    struct SubmitInfo {
        SR_UTILS_NS::Vector<VkCommandBuffer> commandBuffers;
        SR_UTILS_NS::Vector<VkSemaphore> waitSemaphores;
        SR_UTILS_NS::Vector<VkSemaphore> signalSemaphores;

        void Clear() {
            commandBuffers.clear();
            waitSemaphores.clear();
            signalSemaphores.clear();
            m_waitDstStageMask = 0;
        }

        /// The stage mask is common for all wait semaphores
        void SetWaitDstStageMask(VkPipelineStageFlags flags) {
            m_waitDstStageMask = flags;
        }

        /// The result points to the data of this object: it must not be changed until the submit
        EVK_NODISCARD VkSubmitInfo ToVk() {
            m_waitDstStageMasks.assign(waitSemaphores.size(), m_waitDstStageMask);

            VkSubmitInfo submitInfo = Tools::Initializers::SubmitInfo();
            submitInfo.pWaitDstStageMask = m_waitDstStageMasks.data();
            submitInfo.waitSemaphoreCount = static_cast<uint32_t>(waitSemaphores.size());
            submitInfo.pWaitSemaphores = waitSemaphores.data();
            submitInfo.signalSemaphoreCount = static_cast<uint32_t>(signalSemaphores.size());
            submitInfo.pSignalSemaphores = signalSemaphores.data();
            submitInfo.commandBufferCount = static_cast<uint32_t>(commandBuffers.size());
            submitInfo.pCommandBuffers = commandBuffers.data();

            return submitInfo;
        }

    private:
        VkPipelineStageFlags m_waitDstStageMask = 0;
        SR_UTILS_NS::Vector<VkPipelineStageFlags> m_waitDstStageMasks;

    };
}

#endif //SR_ENGINE_SUBMITINFO_H
