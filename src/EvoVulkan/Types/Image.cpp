//
// Created by Monika on 07.02.2022.
//

#include <EvoVulkan/Types/Image.h>
#include <EvoVulkan/Types/CmdBuffer.h>
#include <EvoVulkan/Tools/VulkanTools.h>

namespace EvoVulkan::Types {
    Image Image::Create(const ImageCreateInfo& info) {
        EVK_TRACY_ZONE;

        if (!info.Valid()) {
            VK_ERROR("Image::Create() : create info is invalid!");
            return Image();
        }

        const uint32_t maxMipLevels = Tools::GetMaxMipLevels(EVK_MAX(info.width, info.height));
        if (info.mipLevels > maxMipLevels) {
            VK_WARN("Image::Create() : requested mip levels ({}) is greater than maximum possible ({})!", info.mipLevels, maxMipLevels);
        }

        ImageCreateInfo imageInfo = info;
        imageInfo.mipLevels = EVK_MIN(info.mipLevels, maxMipLevels);

        VkImageCreateInfo createInfo = Tools::Initializers::ImageCreateInfo();
        createInfo.imageType = VK_IMAGE_TYPE_2D;
        createInfo.extent = { imageInfo.width, imageInfo.height, imageInfo.depth };
        createInfo.mipLevels = imageInfo.mipLevels;
        createInfo.arrayLayers = imageInfo.arrayLayers;
        createInfo.format = imageInfo.format;
        createInfo.tiling = imageInfo.cpuUsage ? VK_IMAGE_TILING_LINEAR : VK_IMAGE_TILING_OPTIMAL;
        createInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        createInfo.usage = imageInfo.usage;
        createInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        createInfo.flags = imageInfo.flags;

        if (imageInfo.mipLevels > 1) {
            createInfo.samples = VK_SAMPLE_COUNT_1_BIT;
        }
        else if (imageInfo.sampleCount == 0) {
            createInfo.samples = imageInfo.pAllocator->GetDevice()->GetMSAASamples();
        }
        else {
            createInfo.samples = Tools::Convert::IntToSampleCount(imageInfo.sampleCount);
        }

        Image image = imageInfo.pAllocator->AllocImage(createInfo, imageInfo.cpuUsage);
        image.m_info = imageInfo;

        if (!image.Valid()) {
            VK_ERROR("Image::Create() : failed to create vulkan image!");
        }

        return image;
    }

    bool Image::Valid() const {
        return m_image && m_allocation && m_allocator && m_info.format != VK_FORMAT_UNDEFINED;
    }

    Image Image::Copy() const {
        Image image;
        image.m_info = m_info;
        image.m_image = m_image;
        image.m_allocation = m_allocation;
        image.m_allocator = m_allocator;
        image.m_layout = m_layout;
        return image;
    }

    bool Image::TransitionImageLayout(VkImageLayout layout, VkCommandBuffer commandBuffer) const {
        EVK_TRACY_ZONE;

        /// layouts of depth and stencil are not separated: a barrier must contain both aspects if the format has them
        const VkImageAspectFlags aspect = m_info.aspect == VK_IMAGE_ASPECT_COLOR_BIT ? m_info.aspect : Tools::GetDepthFormatAspect(m_info.format);

        if (!Tools::TransitionImageLayoutEx(commandBuffer, m_image, m_layout, layout, m_info.mipLevels, aspect, m_info.arrayLayers)) {
            return false;
        }

        m_layout = layout;
        return true;
    }

    bool Image::TransitionImageLayout(VkImageLayout layout, CmdBuffer* pBuffer) const {
        EVK_TRACY_ZONE;

        if (pBuffer) {
            if (!pBuffer->IsBegin() && !pBuffer->Begin(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT)) {
                return false;
            }
            return TransitionImageLayout(layout, static_cast<VkCommandBuffer>(*pBuffer));
        }

        auto&& pSingleTimeBuffer = CmdBuffer::BeginSingleTime(m_info.pAllocator->GetDevice(), m_info.pPool);
        if (!pSingleTimeBuffer) {
            return false;
        }

        const bool result = TransitionImageLayout(layout, static_cast<VkCommandBuffer>(*pSingleTimeBuffer));
        delete pSingleTimeBuffer;
        return result;
    }
}

namespace EvoVulkan::Tools {
    VkImageView CreateImageView(const Types::Image& image, VkImageAspectFlags aspect, VkImageViewType viewType, uint32_t layerIndex) {
        const bool isSingleLayer = viewType == VK_IMAGE_VIEW_TYPE_1D || viewType == VK_IMAGE_VIEW_TYPE_2D || viewType == VK_IMAGE_VIEW_TYPE_3D;

        VkImageViewCreateInfo createInfo = Initializers::ImageViewCreateInfo();
        createInfo.image = image;
        createInfo.viewType = viewType;
        createInfo.format = image.GetFormat();
        createInfo.subresourceRange.aspectMask = aspect;
        createInfo.subresourceRange.levelCount = image.GetInfo().mipLevels;
        createInfo.subresourceRange.baseArrayLayer = layerIndex;
        createInfo.subresourceRange.layerCount = isSingleLayer ? 1 : image.GetInfo().arrayLayers - layerIndex;

        VkImageView view = VK_NULL_HANDLE;
        if (vkCreateImageView(*image.GetInfo().pAllocator->GetDevice(), &createInfo, nullptr, &view) != VK_SUCCESS) {
            VK_ERROR("Tools::CreateImageView() : failed to create image view!");
            return VK_NULL_HANDLE;
        }

        return view;
    }
}
