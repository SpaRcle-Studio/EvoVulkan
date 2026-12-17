//
// Created by Monika on 18.06.2023.
//

#ifndef EVO_VULKAN_FRAME_BUFFER_ATTACHMENT_H
#define EVO_VULKAN_FRAME_BUFFER_ATTACHMENT_H

#include <EvoVulkan/Types/Device.h>
#include <EvoVulkan/Types/Image.h>

namespace EvoVulkan::Complexes {
    class FrameBufferAttachment : public Tools::NonCopyable {
    public:
        using Ptr = SR_UTILS_NS::RawPointerHolder<FrameBufferAttachment>;

        FrameBufferAttachment() = default;
        ~FrameBufferAttachment() override;

    public:
        /// Creates an image in the required layout and its view. Returns nullptr on failure
        static Ptr Create(const Types::ImageCreateInfo& imageCreateInfo, VkImageLayout layout, Memory::UploadQueue* pUploadQueue);

        /// View of one layer of the image owned by another attachment. Returns nullptr on failure
        static Ptr CreateLayerView(const FrameBufferAttachment& imageArray, uint32_t layer);

        EVK_NODISCARD VkFormat GetFormat() const noexcept { return m_image.GetFormat(); }
        EVK_NODISCARD const Types::Image& GetImage() const noexcept { return m_image; }
        EVK_NODISCARD VkImageView GetView() const noexcept { return m_view; }

    private:
        bool CreateView(uint32_t layer, bool isArray);

    private:
        Types::Image m_image;
        VkImageView m_view = VK_NULL_HANDLE;
        bool m_isImageOwner = false;

    };
}

#endif //EVO_VULKAN_FRAME_BUFFER_ATTACHMENT_H
