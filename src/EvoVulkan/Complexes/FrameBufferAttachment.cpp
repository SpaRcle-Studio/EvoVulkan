//
// Created by Monika on 18.06.2023.
//

#include <EvoVulkan/Complexes/FrameBufferAttachment.h>
#include <EvoVulkan/Memory/UploadQueue.h>

namespace EvoVulkan::Complexes {
    FrameBufferAttachment::~FrameBufferAttachment() {
        if (m_view != VK_NULL_HANDLE) {
            vkDestroyImageView(*m_image.GetInfo().pAllocator->GetDevice(), m_view, nullptr);
            m_view = VK_NULL_HANDLE;
        }

        if (m_isImageOwner && m_image.Valid()) {
            m_image.GetInfo().pAllocator->FreeImage(m_image);
        }
    }

    FrameBufferAttachment::Ptr FrameBufferAttachment::Create(const Types::ImageCreateInfo& imageCreateInfo, VkImageLayout layout, Memory::UploadQueue* pUploadQueue) {
        EVK_TRACY_ZONE;

        Ptr pAttachment = new FrameBufferAttachment();
        pAttachment->m_isImageOwner = true;
        pAttachment->m_image = Types::Image::Create(imageCreateInfo);

        if (!pAttachment->m_image.Valid()) {
            VK_ERROR("FrameBufferAttachment::Create() : failed to create image!");
            return nullptr;
        }

        if (!pAttachment->CreateView(0, imageCreateInfo.arrayLayers > 1)) {
            VK_ERROR("FrameBufferAttachment::Create() : failed to create image view!");
            return nullptr;
        }

        /// after a submit of the transition the attachment can't be destroyed at once
        if (!pAttachment->m_image.TransitionImageLayout(layout, pUploadQueue)) {
            VK_ERROR("FrameBufferAttachment::Create() : failed to transition image layout!");
            pUploadQueue->WaitIdle();
            return nullptr;
        }

        return pAttachment;
    }

    FrameBufferAttachment::Ptr FrameBufferAttachment::CreateLayerView(const FrameBufferAttachment& imageArray, uint32_t layer) {
        EVK_TRACY_ZONE;

        Ptr pAttachment = new FrameBufferAttachment();
        pAttachment->m_image = imageArray.m_image.Copy();

        if (!pAttachment->CreateView(layer, false)) {
            VK_ERROR("FrameBufferAttachment::CreateLayerView() : failed to create image view!");
            return nullptr;
        }

        return pAttachment;
    }

    bool FrameBufferAttachment::CreateView(uint32_t layer, bool isArray) {
        /// shaders read only depth, a view with both aspects can't be sampled
        const VkImageAspectFlags aspect = m_image.GetAspect() == VK_IMAGE_ASPECT_COLOR_BIT ? VK_IMAGE_ASPECT_COLOR_BIT : VK_IMAGE_ASPECT_DEPTH_BIT;

        m_view = Tools::CreateImageView(m_image, aspect, isArray ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D, layer);
        return m_view != VK_NULL_HANDLE;
    }
}
