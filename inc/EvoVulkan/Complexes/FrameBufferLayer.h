//
// Created by Monika on 18.06.2023.
//

#ifndef SR_ENGINE_FRAMEBUFFERLAYER_H
#define SR_ENGINE_FRAMEBUFFERLAYER_H

#include <EvoVulkan/Complexes/FrameBufferAttachment.h>

namespace EvoVulkan::Complexes {
    class FrameBuffer;

    class FrameBufferLayer : public Tools::NonCopyable {
        using Attachment = FrameBufferAttachment::Ptr;
        using Attachments = SR_UTILS_NS::Vector<Attachment>;
    public:
        explicit FrameBufferLayer(const FrameBuffer* pFrameBuffer);
        ~FrameBufferLayer() override;

    public:
        /// pDepthArray - common depth image of all layers, nullptr - the layer creates its own depth
        bool Initialize(uint32_t index, const FrameBufferAttachment* pDepthArray);
        /// Requires initialized attachments and a render pass of the frame buffer
        bool CreateVulkanFrameBuffer();

        /// The depth resolve if it exists: shaders can't read a multisampled depth as a usual texture
        EVK_NODISCARD const FrameBufferAttachment* GetReadableDepthAttachment() const;

        EVK_NODISCARD const Attachment& GetDepthAttachment() const { return m_depthAttachment; }
        EVK_NODISCARD const Attachments& GetColorAttachments() const { return m_colorAttachments; }
        EVK_NODISCARD const Attachments& GetResolveAttachments() const { return m_resolveAttachments; }
        EVK_NODISCARD VkFramebuffer GetFramebuffer() const { return m_vkFrameBuffer; }
        EVK_NODISCARD VkRenderPass GetRenderPass() const;

    private:
        const FrameBuffer* m_frameBuffer = nullptr;

        Attachments m_colorAttachments;
        Attachments m_resolveAttachments;
        Attachment m_depthAttachment;
        Attachment m_depthResolveAttachment;

        VkFramebuffer m_vkFrameBuffer = VK_NULL_HANDLE;

    };
}

#endif //SR_ENGINE_FRAMEBUFFERLAYER_H
