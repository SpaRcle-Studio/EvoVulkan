//
// Created by Monika on 07.02.2022.
//

#ifndef EVO_VULKAN_IMAGE_H
#define EVO_VULKAN_IMAGE_H

#include <EvoVulkan/Types/Device.h>

namespace EvoVulkan::Memory {
    class Allocator;
}

namespace EvoVulkan::Types {
    class CmdBuffer;
    class CmdPool;

    struct ImageCreateInfo {
        Memory::Allocator* pAllocator = nullptr;
        /// for layout transitions without a command buffer
        CmdPool* pPool = nullptr;
        uint32_t width = 0;
        uint32_t height = 0;
        uint32_t depth = 1;
        VkImageAspectFlags aspect = VK_IMAGE_ASPECT_COLOR_BIT;
        VkFormat format = VK_FORMAT_UNDEFINED;
        VkImageUsageFlags usage = 0;
        /// 0 - the most samples supported by the device
        uint8_t sampleCount = 1;
        uint32_t mipLevels = 1;
        uint32_t arrayLayers = 1;
        VkImageCreateFlags flags = 0;
        /// linear tiling in the host memory
        bool cpuUsage = false;

        EVK_NODISCARD bool Valid() const {
            return width > 0 && height > 0 && pAllocator;
        }
    };

    /// Handle of an image, does not own it: memory is freed by Memory::Allocator::FreeImage
    class DLL_EVK_EXPORT Image : public Tools::NonCopyable {
        friend class Memory::Allocator;
    public:
        Image() = default;
        ~Image() override = default;

        Image(Image&& image) noexcept {
            *this = std::move(image);
        }

        Image& operator=(Image&& image) noexcept {
            m_info = image.m_info;
            m_image = SR_EXCHANGE(image.m_image, nullptr);
            m_allocation = SR_EXCHANGE(image.m_allocation, nullptr);
            m_allocator = SR_EXCHANGE(image.m_allocator, nullptr);
            m_layout = SR_EXCHANGE(image.m_layout, VK_IMAGE_LAYOUT_UNDEFINED);
            return *this;
        }

        operator VkImage() const { return m_image; } /// NOLINT

    public:
        static Image Create(const ImageCreateInfo& info);

        /// Without a command buffer the transition is submitted and the graphics queue is waited
        bool TransitionImageLayout(VkImageLayout layout, CmdBuffer* pBuffer = nullptr) const;
        bool TransitionImageLayout(VkImageLayout layout, VkCommandBuffer commandBuffer) const;

        void SetLayout(VkImageLayout layout) { m_layout = layout; }

        EVK_NODISCARD VkImageLayout GetLayout() const { return m_layout; }
        EVK_NODISCARD VkFormat GetFormat() const { return m_info.format; }
        EVK_NODISCARD VkImageAspectFlags GetAspect() const { return m_info.aspect; }
        EVK_NODISCARD const ImageCreateInfo& GetInfo() const { return m_info; }

        EVK_NODISCARD Image Copy() const;
        EVK_NODISCARD bool Valid() const;

    private:
        ImageCreateInfo m_info;
        VkImage m_image = VK_NULL_HANDLE;
        VmaAllocation m_allocation = VK_NULL_HANDLE;
        VmaAllocator m_allocator = VK_NULL_HANDLE;
        mutable VkImageLayout m_layout = VK_IMAGE_LAYOUT_UNDEFINED;

    };
}

namespace EvoVulkan::Tools {
    /// View of all mip levels. Array and cube views contain all layers starting from layerIndex, other views - one layer
    VkImageView CreateImageView(const Types::Image& image, VkImageAspectFlags aspect, VkImageViewType viewType, uint32_t layerIndex);
}

#endif //EVO_VULKAN_IMAGE_H
