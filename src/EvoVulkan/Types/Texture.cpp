//
// Created by Nikita on 16.05.2021.
//

#include <EvoVulkan/Types/Texture.h>
#include <EvoVulkan/Types/VmaBuffer.h>
#include <EvoVulkan/Types/CmdBuffer.h>
#include <EvoVulkan/Tools/VulkanTools.h>
#include <EvoVulkan/Tools/VulkanInsert.h>

namespace EvoVulkan::Types {
    Texture::~Texture() {
        if (!m_isOwner) {
            return;
        }

        if (m_descriptor.sampler != VK_NULL_HANDLE) {
            vkDestroySampler(*m_loadInfo.pDevice, m_descriptor.sampler, nullptr);
        }

        if (m_descriptor.imageView != VK_NULL_HANDLE) {
            vkDestroyImageView(*m_loadInfo.pDevice, m_descriptor.imageView, nullptr);
        }

        if (m_image.Valid()) {
            m_loadInfo.pAllocator->FreeImage(m_image);
        }
    }

    Texture* Texture::LoadCubeMap(TextureLoadInfo info, const std::array<const uint8_t*, 6>& sides) {
        EVK_TRACY_ZONE;

        if (info.width == 0 || info.height == 0 || !info.pStagingBuffer) {
            VK_ERROR("Texture::LoadCubeMap() : incorrect load info!");
            return nullptr;
        }

        VK_LOG("Texture::LoadCubeMap() : loading new cube map texture...\n\tWidth: {}\n\tHeight: {}", info.width, info.height);

        const uint64_t sideSize = static_cast<uint64_t>(info.width) * info.height * 4;

        info.filter = VK_FILTER_LINEAR;
        info.cpuUsage = false;
        info.preparedMipChain = false;
        info.imageSize = sideSize * sides.size();

        auto&& pMapped = info.pStagingBuffer->Reserve(info.imageSize) ? static_cast<uint8_t*>(info.pStagingBuffer->MapData()) : nullptr;
        if (!pMapped) {
            VK_ERROR("Texture::LoadCubeMap() : failed to map memory!");
            return nullptr;
        }

        for (uint32_t side = 0; side < sides.size(); ++side) {
            memcpy(pMapped + sideSize * side, sides[side], sideSize);
        }

        info.pStagingBuffer->Flush(0, info.imageSize);
        info.pStagingBuffer->Unmap();

        return CreateFromStaging(info, VK_IMAGE_VIEW_TYPE_CUBE, static_cast<uint32_t>(sides.size()));
    }

    Texture* Texture::Load(TextureLoadInfo info, const uint8_t* pPixels) {
        EVK_TRACY_ZONE;

        if (info.imageSize == 0 || info.width == 0 || info.height == 0 || !pPixels || !info.pStagingBuffer) {
            VK_HALT("Texture::Load() : incorrect load info!\n\tImage size: {}\n\tWidth: {}\n\tHeight: {}\n\tHas pixels: {}",
                info.imageSize, info.width, info.height, pPixels != nullptr);
            return nullptr;
        }

        if (info.arrayLayers > 0 && (info.preparedMipChain || Tools::IsBlockCompressedFormat(info.format))) {
            VK_ERROR("Texture::Load() : texture arrays support only uncompressed data without a prepared mip chain!");
            return nullptr;
        }

        if (info.filter == VK_FILTER_LINEAR && !info.pDevice->IsSupportLinearBlitting(info.format)) {
            VK_WARN("Texture::Load() : device does not support linear blitting!");
            info.filter = VK_FILTER_NEAREST;
        }

        VK_LOG("Texture::Load() : loading new texture...\n\tWidth: {}\n\tHeight: {}\n\tMip levels: {}\n\tCPU usage: {}",
            info.width, info.height, info.mipLevels, info.cpuUsage);

        if (!info.pStagingBuffer->Reserve(info.imageSize) || !info.pStagingBuffer->CopyToDevice(pPixels, info.imageSize, true)) {
            VK_ERROR("Texture::Load() : failed to copy pixels to the staging buffer!");
            return nullptr;
        }

        const bool isArray = info.arrayLayers > 0;
        return CreateFromStaging(info, isArray ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D, isArray ? info.arrayLayers : 1);
    }

    Texture* Texture::CreateFromStaging(const TextureLoadInfo& info, VkImageViewType viewType, uint32_t layersCount) {
        const uint32_t maxMipLevels = Tools::GetMaxMipLevels(EVK_MAX(info.width, info.height));
        if (info.mipLevels > maxMipLevels) {
            VK_ERROR("Texture::CreateFromStaging() : requested mip levels ({}) is greater than maximum possible ({})!", info.mipLevels, maxMipLevels);
            return nullptr;
        }

        auto&& pTexture = new Texture();
        pTexture->m_isOwner = true;
        pTexture->m_loadInfo = info;
        if (info.mipLevels == 0) {
            pTexture->m_loadInfo.mipLevels = maxMipLevels;
        }

        if (!pTexture->Create(viewType, layersCount)) {
            VK_ERROR("Texture::CreateFromStaging() : failed to create texture!");
            delete pTexture;
            return nullptr;
        }

        return pTexture;
    }

    bool Texture::Create(VkImageViewType viewType, uint32_t layersCount) {
        EVK_TRACY_ZONE;

        ImageCreateInfo imageCreateInfo;
        imageCreateInfo.pAllocator = m_loadInfo.pAllocator;
        imageCreateInfo.pPool = m_loadInfo.pPool;
        imageCreateInfo.width = m_loadInfo.width;
        imageCreateInfo.height = m_loadInfo.height;
        imageCreateInfo.format = m_loadInfo.format;
        imageCreateInfo.usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
        imageCreateInfo.mipLevels = m_loadInfo.mipLevels;
        imageCreateInfo.arrayLayers = layersCount;
        imageCreateInfo.cpuUsage = m_loadInfo.cpuUsage;
        imageCreateInfo.flags = viewType == VK_IMAGE_VIEW_TYPE_CUBE ? VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT : 0;

        m_image = Image::Create(imageCreateInfo);
        if (!m_image.Valid()) {
            VK_ERROR("Texture::Create() : failed to create image!");
            return false;
        }

        if (!Upload(layersCount)) {
            VK_ERROR("Texture::Create() : failed to upload pixels!");
            return false;
        }

        m_descriptor.imageLayout = m_image.GetLayout();
        m_descriptor.imageView = Tools::CreateImageView(m_image, m_image.GetAspect(), viewType, 0);
        m_descriptor.sampler = Tools::CreateSampler(
            m_loadInfo.pDevice,
            m_loadInfo.mipLevels,
            m_loadInfo.filter /** min filter */,
            m_loadInfo.filter /** mag filter */,
            m_loadInfo.addressMode,
            VK_COMPARE_OP_NEVER
        );

        return m_descriptor.imageView != VK_NULL_HANDLE && m_descriptor.sampler != VK_NULL_HANDLE;
    }

    bool Texture::Upload(uint32_t layersCount) {
        EVK_TRACY_ZONE;

        auto&& pCommandBuffer = CmdBuffer::BeginSingleTime(m_loadInfo.pDevice, m_loadInfo.pPool);
        if (!pCommandBuffer) {
            return false;
        }

        m_image.TransitionImageLayout(VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, pCommandBuffer);

        const bool isMipChainPrepared = m_loadInfo.preparedMipChain || Tools::IsBlockCompressedFormat(m_loadInfo.format);
        bool result = true;

        if (layersCount > 1 || m_loadInfo.arrayLayers > 0) {
            const VkDeviceSize layerSize = m_loadInfo.imageSize / layersCount;

            SR_UTILS_NS::Vector<VkBufferImageCopy> regions(layersCount);
            for (uint32_t layer = 0; layer < layersCount; ++layer) {
                VkBufferImageCopy& region = regions[layer];
                region.bufferOffset = layerSize * layer;
                region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
                region.imageSubresource.baseArrayLayer = layer;
                region.imageSubresource.layerCount = 1;
                region.imageExtent = { m_loadInfo.width, m_loadInfo.height, 1 };
            }

            vkCmdCopyBufferToImage(*pCommandBuffer, *m_loadInfo.pStagingBuffer, m_image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                static_cast<uint32_t>(regions.size()), regions.data());
        }
        else {
            result = Tools::CopyBufferToImage(pCommandBuffer, *m_loadInfo.pStagingBuffer, m_image,
                m_loadInfo.width, m_loadInfo.height, m_loadInfo.mipLevels, m_loadInfo.format, m_loadInfo.preparedMipChain);
        }

        if (isMipChainPrepared) {
            m_image.SetLayout(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        }
        else if (m_loadInfo.mipLevels > 1) {
            GenerateMipmaps(*pCommandBuffer, layersCount);
            m_image.SetLayout(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        }
        else {
            result &= m_image.TransitionImageLayout(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, pCommandBuffer);
        }

        result &= pCommandBuffer->End();
        delete pCommandBuffer;

        return result;
    }

    void Texture::GenerateMipmaps(VkCommandBuffer commandBuffer, uint32_t layersCount) const {
        VkImageSubresourceRange subresourceRange = {};
        subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        subresourceRange.levelCount = 1;
        subresourceRange.layerCount = layersCount;

        VkOffset3D mipSize = { static_cast<int32_t>(m_loadInfo.width), static_cast<int32_t>(m_loadInfo.height), 1 };

        for (uint32_t level = 1; level < m_loadInfo.mipLevels; ++level) {
            subresourceRange.baseMipLevel = level - 1;

            Tools::Insert::ImageMemoryBarrier(
                commandBuffer, m_image,
                VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT,
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                subresourceRange
            );

            const VkOffset3D nextMipSize = { EVK_MAX(mipSize.x / 2, 1), EVK_MAX(mipSize.y / 2, 1), 1 };

            VkImageBlit blit = {};
            blit.srcOffsets[1] = mipSize;
            blit.srcSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, level - 1, 0, layersCount };
            blit.dstOffsets[1] = nextMipSize;
            blit.dstSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, level, 0, layersCount };

            vkCmdBlitImage(commandBuffer,
                m_image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                m_image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                1, &blit, VK_FILTER_LINEAR
            );

            Tools::Insert::ImageMemoryBarrier(
                commandBuffer, m_image,
                VK_ACCESS_TRANSFER_READ_BIT, VK_ACCESS_SHADER_READ_BIT,
                VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                subresourceRange
            );

            mipSize = nextMipSize;
        }

        subresourceRange.baseMipLevel = m_loadInfo.mipLevels - 1;
        Tools::Insert::ImageMemoryBarrier(
            commandBuffer, m_image,
            VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
            subresourceRange
        );
    }

    Texture::RGBAPixel Texture::GetPixel(uint32_t x, uint32_t y, uint32_t z) const {
        EVK_TRACY_ZONE;

        const uint8_t channels = Tools::GetPixelChannelsCount(m_loadInfo.format);
        const uint8_t pixelTypeSize = Tools::GetPixelTypeSize(m_loadInfo.format);
        if (channels * pixelTypeSize == 0) {
            VK_ERROR("Texture::GetPixel() : unsupported format! Format: {}", Tools::Convert::format_to_string(m_loadInfo.format));
            return { };
        }

        const ImageCreateInfo& imageInfo = m_image.GetInfo();
        if (!(imageInfo.usage & VK_IMAGE_USAGE_TRANSFER_SRC_BIT)) {
            VK_ERROR("Texture::GetPixel() : image does not support VK_IMAGE_USAGE_TRANSFER_SRC_BIT!");
            return { };
        }

        if (x >= imageInfo.width || y >= imageInfo.height || z >= imageInfo.depth) {
            VK_ERROR("Texture::GetPixel() : incorrect pixel position! Width: {}, height: {}, depth: {}", imageInfo.width, imageInfo.height, imageInfo.depth);
            return { };
        }

        auto&& pBuffer = VmaBuffer::Create(m_loadInfo.pAllocator, VK_BUFFER_USAGE_TRANSFER_DST_BIT, VMA_MEMORY_USAGE_CPU_ONLY, pixelTypeSize * channels);
        if (!pBuffer) {
            VK_ERROR("Texture::GetPixel() : failed to create buffer!");
            return { };
        }

        auto&& pCommandBuffer = CmdBuffer::BeginSingleTime(m_loadInfo.pDevice, m_loadInfo.pPool);
        if (!pCommandBuffer) {
            VK_ERROR("Texture::GetPixel() : failed to create command buffer!");
            delete pBuffer;
            return { };
        }

        const VkImageLayout layout = m_image.GetLayout();
        m_image.TransitionImageLayout(VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, pCommandBuffer);

        VkBufferImageCopy region = {};
        region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        region.imageSubresource.layerCount = 1;
        region.imageOffset = { static_cast<int32_t>(x), static_cast<int32_t>(y), static_cast<int32_t>(z) };
        region.imageExtent = { 1, 1, 1 };

        {
            EVK_TRACY_ZONE_N("vkCmdCopyImageToBuffer");
            vkCmdCopyImageToBuffer(*pCommandBuffer, m_image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, *pBuffer, 1, &region);
        }

        m_image.TransitionImageLayout(layout, pCommandBuffer);

        delete pCommandBuffer;

        std::array<uint64_t, 4> values = { };
        std::array<uint8_t, 4 * sizeof(uint64_t)> data = { };
        if (pBuffer->CopyFromDevice(data.data())) {
            for (uint8_t channel = 0; channel < channels; ++channel) {
                memcpy(&values[channel], data.data() + channel * pixelTypeSize, pixelTypeSize);
            }
        }

        delete pBuffer;

        return RGBAPixel { values[0], values[1], values[2], values[3] };
    }

    Texture* Texture::Clone() const {
        auto&& pTexture = new Texture();
        pTexture->m_loadInfo = m_loadInfo;
        pTexture->m_image = m_image.Copy();
        pTexture->m_descriptor = m_descriptor;
        return pTexture;
    }
}
