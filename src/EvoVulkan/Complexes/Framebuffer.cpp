//
// Created by Nikita on 13.06.2021.
//

#include <EvoVulkan/Complexes/Framebuffer.h>
#include <EvoVulkan/Memory/UploadQueue.h>
#include <EvoVulkan/Tools/VulkanTools.h>

namespace EvoVulkan::Complexes {
    FrameBuffer::~FrameBuffer() {
        DeInitialize();

        if (m_renderPass.IsReady()) {
            Types::DestroyRenderPass(m_device, &m_renderPass);
        }
    }

    FrameBuffer* FrameBuffer::Create(const FrameBufferCreateInfo& createInfo) {
        EVK_TRACY_ZONE;

        if (!createInfo.colorFormats.empty() && (createInfo.layersCount > 1 || createInfo.arrayLayersCount > 1)) {
            VK_ERROR("FrameBuffer::Create() : several layers are not supported for color attachments!");
            return nullptr;
        }

        auto&& pFrameBuffer = new FrameBuffer();
        pFrameBuffer->m_device = createInfo.pDevice;
        pFrameBuffer->m_allocator = createInfo.pAllocator;
        pFrameBuffer->m_pUploadQueue = createInfo.pUploadQueue;
        pFrameBuffer->m_features = createInfo.features;
        pFrameBuffer->m_colorFormats = createInfo.colorFormats;
        pFrameBuffer->m_layersCount = createInfo.layersCount;
        pFrameBuffer->m_arrayLayersCount = createInfo.arrayLayersCount;
        pFrameBuffer->m_depthAspect = createInfo.depthAspect;
        pFrameBuffer->SetDepthFormat(createInfo.depthFormat);
        pFrameBuffer->SetSampleCount(createInfo.sampleCount);

        if (!pFrameBuffer->ReCreate(createInfo.width, createInfo.height)) {
            VK_ERROR("FrameBuffer::Create() : failed to re-create framebuffer!");
            createInfo.pUploadQueue->WaitIdle();
            delete pFrameBuffer;
            return nullptr;
        }

        return pFrameBuffer;
    }

    bool FrameBuffer::ReCreate(uint32_t width, uint32_t height) {
        EVK_TRACY_ZONE;

        constexpr uint32_t maxLayersCount = 32;
        constexpr uint32_t maxArrayLayersCount = 256;

        DeInitialize();

        m_width = width;
        m_height = height;

        if (m_layersCount == 0 || m_layersCount > maxLayersCount || m_arrayLayersCount == 0 || m_arrayLayersCount > maxArrayLayersCount) {
            VK_ERROR("FrameBuffer::ReCreate() : invalid layers count! Layers: {}, array layers: {}", m_layersCount, m_arrayLayersCount);
            return false;
        }

        if (m_width == 0 || m_height == 0) {
            VK_ERROR("FrameBuffer::ReCreate() : invalid sizes!");
            return false;
        }

        if (!CreateRenderPass()) {
            VK_ERROR("FrameBuffer::ReCreate() : failed to create render pass!");
            return false;
        }

        if (!CreateLayers()) {
            VK_ERROR("FrameBuffer::ReCreate() : failed to create layers!");
            return false;
        }

        if (!CreateSampler()) {
            VK_ERROR("FrameBuffer::ReCreate() : failed to create sampler!");
            return false;
        }

        return true;
    }

    void FrameBuffer::DeInitialize() {
        EVK_TRACY_ZONE;

        m_layers.clear();
        m_depthAttachment.Reset();

        if (m_sampler != VK_NULL_HANDLE) {
            vkDestroySampler(*m_device, m_sampler, nullptr);
            m_sampler = VK_NULL_HANDLE;
        }
    }

    bool FrameBuffer::CreateSampler() {
        VkSamplerCreateInfo createInfo = Tools::Initializers::SamplerCreateInfo();
        createInfo.magFilter = VK_FILTER_NEAREST;
        createInfo.minFilter = VK_FILTER_NEAREST;
        createInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
        createInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        createInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        createInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        createInfo.maxLod = 1.0f;
        createInfo.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;

        if (vkCreateSampler(*m_device, &createInfo, nullptr, &m_sampler) != VK_SUCCESS) {
            VK_ERROR("FrameBuffer::CreateSampler() : failed to create vulkan sampler!");
            return false;
        }

        return true;
    }

    bool FrameBuffer::CreateRenderPass() {
        EVK_TRACY_ZONE;

        if (m_renderPass.IsReady()) {
            if (!m_dirtyRenderPass) {
                return true;
            }
            Types::DestroyRenderPass(m_device, &m_renderPass);
        }
        m_dirtyRenderPass = false;

        SR_UTILS_NS::Vector<VkAttachmentDescription2> attachments;

        VkAttachmentDescription2 resolveDescription = {};
        resolveDescription.sType = VK_STRUCTURE_TYPE_ATTACHMENT_DESCRIPTION_2;
        resolveDescription.samples = VK_SAMPLE_COUNT_1_BIT;
        resolveDescription.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        resolveDescription.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        resolveDescription.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        resolveDescription.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        resolveDescription.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        resolveDescription.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

        VkAttachmentDescription2 colorDescription = resolveDescription;
        colorDescription.samples = GetSampleCount();
        colorDescription.loadOp = m_features.colorLoad ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR;
        colorDescription.initialLayout = m_features.colorShaderRead ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        colorDescription.finalLayout = colorDescription.initialLayout;

        for (auto&& format : m_colorFormats) {
            colorDescription.format = format;
            attachments.push_back(colorDescription);

            if (IsMultisampleEnabled()) {
                resolveDescription.format = format;
                attachments.push_back(resolveDescription);
            }
        }

        if (IsDepthEnabled()) {
            const VkImageLayout depthLayout = Tools::FindDepthFormatLayout(m_depthAspect, m_features.depthShaderRead);

            VkAttachmentDescription2 depthDescription = colorDescription;
            depthDescription.format = m_depthFormat;
            depthDescription.loadOp = m_features.depthLoad ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR;
            /// the content of an image with an undefined layout can't be loaded
            depthDescription.initialLayout = m_features.depthShaderRead && !m_features.depthLoad ? VK_IMAGE_LAYOUT_UNDEFINED : depthLayout;
            depthDescription.finalLayout = depthLayout;
            attachments.push_back(depthDescription);

            if (IsDepthResolveEnabled()) {
                resolveDescription.format = m_depthFormat;
                resolveDescription.finalLayout = depthLayout;
                attachments.push_back(resolveDescription);
            }
        }

        m_renderPass = Types::CreateRenderPass(
            m_device,
            attachments,
            static_cast<uint8_t>(Tools::Convert::SampleCountToInt(GetSampleCount())),
            m_depthAspect,
            m_depthFormat
        );

        if (!m_renderPass.IsReady()) {
            VK_ERROR("FrameBuffer::CreateRenderPass() : failed to create render pass!");
            return false;
        }

        /// the resolve of depth is not cleared and is the last attachment, so it needs no clear value
        m_clearValues.clear();
        const uint32_t colorsCount = static_cast<uint32_t>(m_colorFormats.size()) * (IsMultisampleEnabled() ? 2 : 1);
        for (uint32_t i = 0; i < colorsCount; ++i) {
            m_clearValues.emplace_back(VkClearValue { .color = {{ 0.0f, 0.0f, 0.0f, 1.0f }} });
        }
        if (IsDepthEnabled()) {
            m_clearValues.emplace_back(VkClearValue { .depthStencil = { 1.0f, 0 } });
        }

        return true;
    }

    bool FrameBuffer::CreateLayers() {
        EVK_TRACY_ZONE;

        if (IsDepthEnabled() && m_layersCount > 1) {
            m_depthAttachment = CreateDepthAttachment(m_layersCount);
            if (!m_depthAttachment) {
                VK_ERROR("FrameBuffer::CreateLayers() : failed to create depth attachment!");
                return false;
            }
        }

        for (uint32_t layerIndex = 0; layerIndex < m_layersCount; ++layerIndex) {
            SR_UTILS_NS::RawPointerHolder<FrameBufferLayer> pLayer = new FrameBufferLayer(this);

            if (!pLayer->Initialize(layerIndex, m_depthAttachment.Get()) || !pLayer->CreateVulkanFrameBuffer()) {
                VK_ERROR("FrameBuffer::CreateLayers() : failed to initialize layer {}!", layerIndex);
                /// attachments of the layer are destroyed with it
                m_pUploadQueue->WaitIdle();
                return false;
            }

            m_layers.emplace_back(std::move(pLayer));
        }

        return true;
    }

    Types::ImageCreateInfo FrameBuffer::GetImageCreateInfo(VkFormat format, VkImageUsageFlags usage, uint32_t arrayLayers) const {
        Types::ImageCreateInfo createInfo;
        createInfo.pAllocator = m_allocator;
        createInfo.width = m_width;
        createInfo.height = m_height;
        createInfo.format = format;
        createInfo.usage = usage;
        createInfo.arrayLayers = arrayLayers;
        return createInfo;
    }

    FrameBuffer::Attachment FrameBuffer::CreateColorAttachment(VkFormat format, uint32_t arrayLayers) const {
        const VkImageUsageFlags usage =
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
            (m_features.colorShaderRead ? VK_IMAGE_USAGE_SAMPLED_BIT : 0) |
            (m_features.colorTransferSrc ? VK_IMAGE_USAGE_TRANSFER_SRC_BIT : 0) |
            (m_features.colorTransferDst ? VK_IMAGE_USAGE_TRANSFER_DST_BIT : 0) |
            (m_features.colorStorage ? VK_IMAGE_USAGE_STORAGE_BIT : 0);

        Types::ImageCreateInfo createInfo = GetImageCreateInfo(format, usage, arrayLayers);
        createInfo.sampleCount = static_cast<uint8_t>(Tools::Convert::SampleCountToInt(GetSampleCount()));

        const VkImageLayout layout = m_features.colorShaderRead ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        return FrameBufferAttachment::Create(createInfo, layout, m_pUploadQueue);
    }

    FrameBuffer::Attachment FrameBuffer::CreateResolveAttachment(VkFormat format, uint32_t arrayLayers) const {
        const VkImageUsageFlags usage =
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT |
            (m_features.colorTransferSrc ? VK_IMAGE_USAGE_TRANSFER_SRC_BIT : 0);

        return FrameBufferAttachment::Create(GetImageCreateInfo(format, usage, arrayLayers), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, m_pUploadQueue);
    }

    FrameBuffer::Attachment FrameBuffer::CreateDepthAttachment(uint32_t arrayLayers) const {
        const VkImageUsageFlags usage =
            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
            (m_features.depthShaderRead ? VK_IMAGE_USAGE_SAMPLED_BIT : 0) |
            (m_features.depthTransferSrc ? VK_IMAGE_USAGE_TRANSFER_SRC_BIT : 0) |
            (m_features.depthTransferDst ? VK_IMAGE_USAGE_TRANSFER_DST_BIT : 0);

        Types::ImageCreateInfo createInfo = GetImageCreateInfo(m_depthFormat, usage, arrayLayers);
        createInfo.aspect = m_depthAspect;
        createInfo.sampleCount = static_cast<uint8_t>(Tools::Convert::SampleCountToInt(GetSampleCount()));

        return FrameBufferAttachment::Create(createInfo, Tools::FindDepthFormatLayout(m_depthAspect, m_features.depthShaderRead), m_pUploadQueue);
    }

    FrameBuffer::Attachment FrameBuffer::CreateDepthResolveAttachment(uint32_t arrayLayers) const {
        constexpr VkImageUsageFlags usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;

        Types::ImageCreateInfo createInfo = GetImageCreateInfo(m_depthFormat, usage, arrayLayers);
        createInfo.aspect = m_depthAspect;

        return FrameBufferAttachment::Create(createInfo, Tools::FindDepthFormatLayout(m_depthAspect, true), m_pUploadQueue);
    }

    Types::Texture* FrameBuffer::AllocateTextureReference(const FrameBufferAttachment* pAttachment) const {
        auto&& pTexture = new Types::Texture();

        pTexture->m_image = pAttachment->GetImage().Copy();
        pTexture->m_descriptor = { m_sampler, pAttachment->GetView(), pTexture->m_image.GetLayout() };

        pTexture->m_loadInfo.format = pAttachment->GetFormat();
        pTexture->m_loadInfo.pDevice = m_device;
        pTexture->m_loadInfo.pUploadQueue = m_pUploadQueue;
        pTexture->m_loadInfo.pAllocator = m_allocator;
        pTexture->m_loadInfo.width = m_width;
        pTexture->m_loadInfo.height = m_height;
        pTexture->m_loadInfo.mipLevels = 1;

        return pTexture;
    }

    SR_UTILS_NS::Vector<Types::Texture*> FrameBuffer::AllocateColorTextureReferences() const {
        SR_UTILS_NS::Vector<Types::Texture*> references;
        for (auto&& pLayer : m_layers) {
            auto&& attachments = IsMultisampleEnabled() ? pLayer->GetResolveAttachments() : pLayer->GetColorAttachments();
            for (auto&& pAttachment : attachments) {
                references.emplace_back(AllocateTextureReference(pAttachment.Get()));
            }
        }
        return references;
    }

    SR_UTILS_NS::Vector<Types::Texture*> FrameBuffer::AllocateDepthTextureReferences() const {
        SR_UTILS_NS::Vector<Types::Texture*> references;
        if (!IsDepthEnabled() || m_depthAspect != VK_IMAGE_ASPECT_DEPTH_BIT) {
            return references;
        }

        for (auto&& pLayer : m_layers) {
            references.emplace_back(AllocateTextureReference(pLayer->GetReadableDepthAttachment()));
        }
        return references;
    }

    Types::Texture* FrameBuffer::AllocateDepthTextureReference() const {
        if (!IsDepthEnabled() || m_layers.empty()) {
            return nullptr;
        }
        return AllocateTextureReference(m_depthAttachment ? m_depthAttachment.Get() : m_layers.front()->GetReadableDepthAttachment());
    }

    bool FrameBuffer::IsMultisampleEnabled() const {
        return m_device->IsMultiSamplingEnabled() && m_sampleCount > 1;
    }

    bool FrameBuffer::IsDepthEnabled() const {
        return m_depthAspect != Tools::Initializers::EVK_IMAGE_ASPECT_NONE && m_depthFormat != VK_FORMAT_UNDEFINED;
    }

    bool FrameBuffer::IsDepthResolveEnabled() const {
        return IsDepthEnabled() && IsMultisampleEnabled() && m_features.depthShaderRead;
    }

    VkSampleCountFlagBits FrameBuffer::GetSampleCount() const {
        return IsMultisampleEnabled() ? Tools::Convert::IntToSampleCount(m_sampleCount) : VK_SAMPLE_COUNT_1_BIT;
    }

    void FrameBuffer::SetSampleCount(uint8_t sampleCount) {
        const uint8_t maxSampleCount = m_device->GetMSAASamplesCount();
        const uint8_t newSampleCount = sampleCount == 0 ? maxSampleCount : EVK_MIN(sampleCount, maxSampleCount);

        m_dirtyRenderPass |= m_sampleCount != newSampleCount;
        m_sampleCount = newSampleCount;
    }

    void FrameBuffer::SetLayersCount(uint32_t layersCount) {
        m_layersCount = layersCount;
    }

    void FrameBuffer::SetArrayLayersCount(uint32_t arrayLayersCount) {
        m_arrayLayersCount = arrayLayersCount;
    }

    void FrameBuffer::SetDepthAspect(VkImageAspectFlags depthAspect) {
        m_dirtyRenderPass |= m_depthAspect != depthAspect;
        m_depthAspect = depthAspect;
    }

    void FrameBuffer::SetDepthFormat(VkFormat depthFormat) {
        if (!Tools::IsFormatInRange(depthFormat)) {
            VK_HALT("FrameBuffer::SetDepthFormat() : format is not in a range!");
            return;
        }
        m_dirtyRenderPass |= m_depthFormat != depthFormat;
        m_depthFormat = depthFormat;
    }

    void FrameBuffer::SetFeatures(const FrameBufferFeatures& features) {
        m_dirtyRenderPass |= m_features != features;
        m_features = features;
    }
}
