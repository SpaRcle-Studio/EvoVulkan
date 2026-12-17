//
// Created by Monika on 18.06.2023.
//

#include <EvoVulkan/Complexes/FrameBufferLayer.h>
#include <EvoVulkan/Complexes/Framebuffer.h>

namespace EvoVulkan::Complexes {
    FrameBufferLayer::FrameBufferLayer(const FrameBuffer* pFrameBuffer)
        : m_frameBuffer(pFrameBuffer)
    { }

    FrameBufferLayer::~FrameBufferLayer() {
        if (m_vkFrameBuffer != VK_NULL_HANDLE) {
            vkDestroyFramebuffer(*m_frameBuffer->GetDevice(), m_vkFrameBuffer, nullptr);
            m_vkFrameBuffer = VK_NULL_HANDLE;
        }
    }

    bool FrameBufferLayer::Initialize(uint32_t index, const FrameBufferAttachment* pDepthArray) {
        EVK_TRACY_ZONE;

        const uint32_t arrayLayersCount = m_frameBuffer->GetArrayLayersCount();

        for (auto&& format : m_frameBuffer->GetColorFormats()) {
            auto&& pColorAttachment = m_colorAttachments.emplace_back(m_frameBuffer->CreateColorAttachment(format, arrayLayersCount));
            if (!pColorAttachment) {
                VK_ERROR("FrameBufferLayer::Initialize() : failed to create color attachment!");
                return false;
            }

            if (!m_frameBuffer->IsMultisampleEnabled()) {
                continue;
            }

            auto&& pResolveAttachment = m_resolveAttachments.emplace_back(m_frameBuffer->CreateResolveAttachment(format, arrayLayersCount));
            if (!pResolveAttachment) {
                VK_ERROR("FrameBufferLayer::Initialize() : failed to create color resolve attachment!");
                return false;
            }
        }

        if (!m_frameBuffer->IsDepthEnabled()) {
            return true;
        }

        m_depthAttachment = pDepthArray
            ? FrameBufferAttachment::CreateLayerView(*pDepthArray, index)
            : m_frameBuffer->CreateDepthAttachment(arrayLayersCount);

        if (!m_depthAttachment) {
            VK_ERROR("FrameBufferLayer::Initialize() : failed to create depth attachment!");
            return false;
        }

        if (m_frameBuffer->IsDepthResolveEnabled()) {
            m_depthResolveAttachment = m_frameBuffer->CreateDepthResolveAttachment(arrayLayersCount);
            if (!m_depthResolveAttachment) {
                VK_ERROR("FrameBufferLayer::Initialize() : failed to create depth resolve attachment!");
                return false;
            }
        }

        return true;
    }

    bool FrameBufferLayer::CreateVulkanFrameBuffer() {
        EVK_TRACY_ZONE;

        /// the order must be the same as in Types::CreateRenderPass
        SR_UTILS_NS::Vector<VkImageView> attachments;
        for (uint32_t i = 0; i < m_colorAttachments.size(); ++i) {
            attachments.push_back(m_colorAttachments[i]->GetView());
            if (!m_resolveAttachments.empty()) {
                attachments.push_back(m_resolveAttachments[i]->GetView());
            }
        }
        if (m_depthAttachment) {
            attachments.push_back(m_depthAttachment->GetView());
        }
        if (m_depthResolveAttachment) {
            attachments.push_back(m_depthResolveAttachment->GetView());
        }

        const Types::RenderPass renderPass = m_frameBuffer->GetRenderPass();
        if (renderPass.m_countAttachments != attachments.size()) {
            VK_ERROR("FrameBufferLayer::CreateVulkanFrameBuffer() : incompatible attachments!\n\tRender pass: {}\n\tFramebuffer: {}",
                renderPass.m_countAttachments, attachments.size());
            return false;
        }

        const VkExtent2D extent = m_frameBuffer->GetExtent2D();

        VkFramebufferCreateInfo createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        createInfo.renderPass = renderPass;
        createInfo.attachmentCount = static_cast<uint32_t>(attachments.size());
        createInfo.pAttachments = attachments.data();
        createInfo.width = extent.width;
        createInfo.height = extent.height;
        createInfo.layers = m_frameBuffer->GetArrayLayersCount();

        const VkResult result = vkCreateFramebuffer(*m_frameBuffer->GetDevice(), &createInfo, nullptr, &m_vkFrameBuffer);
        if (result != VK_SUCCESS) {
            VK_ERROR("FrameBufferLayer::CreateVulkanFrameBuffer() : failed to create vulkan framebuffer! Reason: {}", Tools::Convert::result_to_description(result));
            return false;
        }

        return true;
    }

    const FrameBufferAttachment* FrameBufferLayer::GetReadableDepthAttachment() const {
        return m_depthResolveAttachment ? m_depthResolveAttachment.Get() : m_depthAttachment.Get();
    }

    VkRenderPass FrameBufferLayer::GetRenderPass() const {
        return m_frameBuffer->GetRenderPass();
    }
}
