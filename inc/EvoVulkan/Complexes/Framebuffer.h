//
// Created by Nikita on 12.04.2021.
//

#ifndef EVO_VULKAN_FRAME_BUFFER_H
#define EVO_VULKAN_FRAME_BUFFER_H

#include <EvoVulkan/Types/Device.h>
#include <EvoVulkan/Types/Texture.h>
#include <EvoVulkan/Types/RenderPass.h>
#include <EvoVulkan/Complexes/FrameBufferLayer.h>

namespace EvoVulkan::Complexes {
    struct FrameBufferFeatures {
        bool depthLoad = false;
        bool colorLoad = false;
        bool depthTransferSrc = false;
        bool colorTransferSrc = false;
        bool depthTransferDst = false;
        bool colorTransferDst = false;
        bool depthShaderRead = false;
        bool colorShaderRead = true;
        bool colorStorage = false;

        bool operator==(const FrameBufferFeatures& other) const = default;

    };

    struct FrameBufferCreateInfo {
        Types::Device* pDevice = nullptr;
        Memory::Allocator* pAllocator = nullptr;
        Memory::UploadQueue* pUploadQueue = nullptr;
        FrameBufferFeatures features;
        SR_UTILS_NS::Vector<VkFormat> colorFormats;
        uint32_t width = 0;
        uint32_t height = 0;
        /// every layer has its own vulkan frame buffer, only for frame buffers without colors
        uint32_t layersCount = 1;
        /// layers of one vulkan frame buffer (gl_Layer), only for frame buffers without colors
        uint32_t arrayLayersCount = 1;
        /// 0 - the most samples supported by the device
        uint8_t sampleCount = 1;
        VkImageAspectFlags depthAspect = Tools::Initializers::EVK_IMAGE_ASPECT_NONE;
        VkFormat depthFormat = VK_FORMAT_UNDEFINED;
    };

    class DLL_EVK_EXPORT FrameBuffer : public Tools::NonCopyable {
        friend class FrameBufferLayer;
        using FrameBufferLayers = SR_UTILS_NS::Vector<SR_UTILS_NS::RawPointerHolder<FrameBufferLayer>>;
        using Attachment = FrameBufferAttachment::Ptr;
    private:
        FrameBuffer() = default;

    public:
        ~FrameBuffer() override;

        static FrameBuffer* Create(const FrameBufferCreateInfo& createInfo);

    public:
        bool ReCreate(uint32_t width, uint32_t height);

        void SetSampleCount(uint8_t sampleCount);
        void SetLayersCount(uint32_t layersCount);
        void SetArrayLayersCount(uint32_t arrayLayersCount);
        void SetDepthFormat(VkFormat depthFormat);
        void SetDepthAspect(VkImageAspectFlags depthAspect);
        void SetFeatures(const FrameBufferFeatures& features);

    public:
        /// Textures refer to attachments until the next ReCreate. The caller owns the textures
        EVK_NODISCARD SR_UTILS_NS::Vector<Types::Texture*> AllocateColorTextureReferences() const;
        EVK_NODISCARD SR_UTILS_NS::Vector<Types::Texture*> AllocateDepthTextureReferences() const;
        /// Depth of all layers as an array, or the depth of the only layer
        EVK_NODISCARD Types::Texture* AllocateDepthTextureReference() const;

        EVK_NODISCARD bool IsMultisampleEnabled() const;
        EVK_NODISCARD bool IsDepthEnabled() const;
        /// Shaders can't read a multisampled depth as a usual texture
        EVK_NODISCARD bool IsDepthResolveEnabled() const;

        EVK_NODISCARD VkSampleCountFlagBits GetSampleCount() const;
        EVK_NODISCARD VkViewport GetViewport() const { return Tools::Initializers::Viewport(static_cast<float_t>(m_width), static_cast<float_t>(m_height), 0.0f, 1.0f); }
        EVK_NODISCARD VkRect2D GetScissor() const { return Tools::Initializers::Rect2D(0, 0, m_width, m_height); }
        EVK_NODISCARD VkRect2D GetRenderPassArea() const noexcept { return { VkOffset2D(), { m_width, m_height } }; }
        EVK_NODISCARD VkExtent2D GetExtent2D() const noexcept { return VkExtent2D { m_width, m_height }; }

        EVK_NODISCARD const SR_UTILS_NS::Vector<VkFormat>& GetColorFormats() const noexcept { return m_colorFormats; }
        EVK_NODISCARD Types::RenderPass GetRenderPass() const noexcept { return m_renderPass; }
        EVK_NODISCARD const FrameBufferLayers& GetLayers() const noexcept { return m_layers; }
        EVK_NODISCARD uint32_t GetArrayLayersCount() const noexcept { return m_arrayLayersCount; }
        EVK_NODISCARD Types::Device* GetDevice() const noexcept { return m_device; }
        EVK_NODISCARD const FrameBufferFeatures& GetFeatures() const { return m_features; }

        EVK_NODISCARD uint32_t GetCountClearValues() const { return static_cast<uint32_t>(m_clearValues.size()); }
        EVK_NODISCARD const VkClearValue* GetClearValues() const { return m_clearValues.data(); }

    private:
        void DeInitialize();

        bool CreateRenderPass();
        bool CreateLayers();
        bool CreateSampler();

        EVK_NODISCARD Attachment CreateColorAttachment(VkFormat format, uint32_t arrayLayers) const;
        EVK_NODISCARD Attachment CreateResolveAttachment(VkFormat format, uint32_t arrayLayers) const;
        EVK_NODISCARD Attachment CreateDepthAttachment(uint32_t arrayLayers) const;
        EVK_NODISCARD Attachment CreateDepthResolveAttachment(uint32_t arrayLayers) const;

        EVK_NODISCARD Types::ImageCreateInfo GetImageCreateInfo(VkFormat format, VkImageUsageFlags usage, uint32_t arrayLayers) const;
        EVK_NODISCARD Types::Texture* AllocateTextureReference(const FrameBufferAttachment* pAttachment) const;

    private:
        Types::Device* m_device = nullptr;
        Memory::Allocator* m_allocator = nullptr;
        Memory::UploadQueue* m_pUploadQueue = nullptr;

        FrameBufferFeatures m_features;
        SR_UTILS_NS::Vector<VkFormat> m_colorFormats;
        VkImageAspectFlags m_depthAspect = Tools::Initializers::EVK_IMAGE_ASPECT_NONE;
        VkFormat m_depthFormat = VK_FORMAT_UNDEFINED;

        uint32_t m_width = 0;
        uint32_t m_height = 0;
        uint32_t m_layersCount = 1;
        uint32_t m_arrayLayersCount = 1;
        uint8_t m_sampleCount = 1;

        Types::RenderPass m_renderPass;
        bool m_dirtyRenderPass = false;

        /// common depth image of several layers
        Attachment m_depthAttachment;
        FrameBufferLayers m_layers;
        VkSampler m_sampler = VK_NULL_HANDLE;

        SR_UTILS_NS::Vector<VkClearValue> m_clearValues;

    };
}

#endif //EVO_VULKAN_FRAME_BUFFER_H
