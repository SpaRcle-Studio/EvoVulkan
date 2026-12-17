//
// Created by Nikita on 11.06.2021.
//

#include <EvoVulkan/Memory/Allocator.h>
#include <EvoVulkan/Types/MultisampleTarget.h>
#include <EvoVulkan/Tools/VulkanTools.h>

namespace EvoVulkan::Types {
    MultisampleTarget* MultisampleTarget::Create(
        Device* pDevice,
        Memory::Allocator* pAllocator,
        CmdPool* pCmdPool,
        uint32_t width,
        uint32_t height,
        const SR_UTILS_NS::Vector<VkFormat>& formats,
        uint8_t sampleCount,
        uint32_t layersCount,
        VkImageAspectFlags depthAspect,
        VkFormat depthFormat
    ) {
        auto&& pMultisample = new MultisampleTarget();

        pMultisample->m_device = pDevice;
        pMultisample->m_allocator = pAllocator;
        pMultisample->m_cmdPool = pCmdPool;
        pMultisample->m_formats = formats;
        pMultisample->m_sampleCount = sampleCount == 0 ? pDevice->GetMSAASamplesCount() : sampleCount;
        pMultisample->m_depthAspect = depthAspect;
        pMultisample->m_depthFormat = depthFormat;
        pMultisample->m_layersCount = layersCount;

        if (!pMultisample->ReCreate(width, height)) {
            VK_ERROR("MultisampleTarget::Create() : failed to re-create multisample!");
            pMultisample->Destroy();
            pMultisample->Free();
            return nullptr;
        }

        return pMultisample;
    }

    bool MultisampleTarget::ReCreate(uint32_t width, uint32_t height) {
        EVK_TRACY_ZONE;
        VK_LOG("MultisampleTarget::ReCreate() : re-create multisample...\n\tWidth: {}\n\tHeight: {}", width, height);

        Destroy();

        m_width = width;
        m_height = height;

        if (m_sampleCount > 1 && !m_formats.empty()) {
            if (!m_device->IsMultiSamplingEnabled()) {
                VK_ERROR("MultisampleTarget::ReCreate() : multisampling is unsupported!");
                return false;
            }

            m_resolves.resize(m_formats.size());
            for (uint32_t i = 0; i < m_formats.size(); ++i) {
                if (!CreateTarget(m_resolves[i], m_formats[i], VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT)) {
                    VK_ERROR("MultisampleTarget::ReCreate() : failed to create resolve target!");
                    return false;
                }
            }
        }

        if (m_depthAspect != Tools::Initializers::EVK_IMAGE_ASPECT_NONE && m_depthFormat != VK_FORMAT_UNDEFINED) {
            if (!CreateTarget(m_depth, m_depthFormat, m_depthAspect, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT)) {
                VK_ERROR("MultisampleTarget::ReCreate() : failed to create depth target!");
                return false;
            }
        }

        return true;
    }

    void MultisampleTarget::Destroy() {
        for (auto&& resolve : m_resolves) {
            DestroyTarget(resolve);
        }
        m_resolves.clear();

        DestroyTarget(m_depth);
    }

    bool MultisampleTarget::CreateTarget(Target& target, VkFormat format, VkImageAspectFlags aspect, VkImageUsageFlags usage) const {
        ImageCreateInfo imageCreateInfo;
        imageCreateInfo.pAllocator = m_allocator;
        imageCreateInfo.pPool = m_cmdPool;
        imageCreateInfo.width = m_width;
        imageCreateInfo.height = m_height;
        imageCreateInfo.aspect = aspect;
        imageCreateInfo.format = format;
        imageCreateInfo.usage = usage;
        imageCreateInfo.sampleCount = m_sampleCount;
        imageCreateInfo.arrayLayers = m_layersCount;

        target.m_image = Image::Create(imageCreateInfo);
        if (!target.m_image.Valid()) {
            return false;
        }

        const VkImageViewType viewType = m_layersCount > 1 ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D;
        target.m_view = Tools::CreateImageView(target.m_image, aspect, viewType, 0);

        return target.m_view != VK_NULL_HANDLE;
    }

    void MultisampleTarget::DestroyTarget(Target& target) const {
        if (target.m_view != VK_NULL_HANDLE) {
            vkDestroyImageView(*m_device, target.m_view, nullptr);
            target.m_view = VK_NULL_HANDLE;
        }

        if (target.m_image.Valid()) {
            m_allocator->FreeImage(target.m_image);
        }
    }

    VkImageView MultisampleTarget::GetResolve(uint32_t id) const noexcept {
        return id < m_resolves.size() ? m_resolves[id].m_view : VK_NULL_HANDLE;
    }
}
