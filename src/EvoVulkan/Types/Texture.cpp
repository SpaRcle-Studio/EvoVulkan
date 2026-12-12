//
// Created by Nikita on 16.05.2021.
//

#include <EvoVulkan/Types/Texture.h>
#include <EvoVulkan/Types/Image.h>
#include <EvoVulkan/Types/VmaBuffer.h>
#include <EvoVulkan/Types/Device.h>
#include <EvoVulkan/DescriptorManager.h>
#include <EvoVulkan/Memory/Allocator.h>
#include <EvoVulkan/Profile.h>

uint64_t GetDataSize(uint32_t w, uint32_t h, uint8_t level) {
    uint64_t dataSize = 0;
    for (uint8_t i = 0; i < level; i++) {
        dataSize += w * h * 4 * 6;
        w /= 2;
        h /= 2;
    }
    return dataSize;
}

uint64_t GetImageSize(uint32_t w, uint32_t h, uint8_t level, uint8_t face) {
    for (uint8_t i = 0; i < level; i++) {
        w /= 2;
        h /= 2;
    }

    return (w * h * 4) * face;
}

EvoVulkan::Types::Texture::~Texture() {
    if (m_isClone) {
        return;
    }

    if (m_loadInfo.pDescriptorManager && (m_descriptorSet != VK_NULL_HANDLE)) {
        m_loadInfo.pDescriptorManager->FreeDescriptorSet(&m_descriptorSet);
        m_loadInfo.pDescriptorManager = nullptr;
    }

    if (!m_canBeDestroyed) {
        return;
    }

    if (m_sampler != VK_NULL_HANDLE) {
        vkDestroySampler(*m_loadInfo.pDevice, m_sampler, nullptr);
        m_sampler = VK_NULL_HANDLE;
    }

    if (m_view != VK_NULL_HANDLE) {
        vkDestroyImageView(*m_loadInfo.pDevice, m_view, nullptr);
        m_view = VK_NULL_HANDLE;
    }

    if (m_image.Valid()) {
        m_loadInfo.pAllocator->FreeImage(m_image);
    }
}

EvoVulkan::Types::Texture* EvoVulkan::Types::Texture::LoadCubeMap(TextureLoadInfo info, const std::array<const uint8_t*, 6>& sides)
{
    if (info.width <= 0 || info.height <= 0) {
        VK_ERROR("Texture::LoadCubeMap() : incorrect texture size!");
        return nullptr;
    }

    info.filter = VkFilter::VK_FILTER_LINEAR;

    if (info.mipLevels == 0) {
        info.mipLevels = std::floor(std::log2(EVK_MAX(info.width, info.height))) + 1;
    }

    VK_LOG("Texture::LoadCubeMap() : loading new cube map texture... \n\tWidth: " +
           std::to_string(info.width) + "\n\tHeight: " + std::to_string(info.height));

    auto&& texture = new Texture();
    {
        texture->m_canBeDestroyed    = true;
        texture->m_loadInfo          = info;
        texture->m_cubeMap           = true;
    }

    const VkDeviceSize imageSize = info.width * info.height * 4 * 6;

    info.pStagingBuffer->Reserve(imageSize * 2);  // TODO: imageSize * 2? Check correctly or fix
    if (void* data = info.pStagingBuffer->MapData(); !data || !info.pStagingBuffer) {
        VK_ERROR("Texture::LoadCubeMap() : failed to map memory!");
        return nullptr;
    }
    else {
        const uint64_t layerSize = imageSize / 6;
        for (uint8_t i = 0; i < 6; ++i) {
            memcpy(static_cast<uint8_t *>(data) + (layerSize * i), sides[i], layerSize);
        }
        info.pStagingBuffer->Unmap();
    }

    auto&& imageCI = Types::ImageCreateInfo(
        texture->m_loadInfo.pAllocator,
        info.pPool,
        texture->m_loadInfo.width, texture->m_loadInfo.height,
        1 /** depth */,
        VK_IMAGE_ASPECT_COLOR_BIT,
        texture->m_loadInfo.format,
        VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT /** usage */,
        1 /** sample count */,
        false /** cpu usage */,
        texture->m_loadInfo.mipLevels,
        6 /** array layers */,
        VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT /** flags */
    );

    if (!(texture->m_image = Types::Image::Create(imageCI)).Valid()) {
        VK_ERROR("Texture::LoadCubeMap() : failed to create image!");
        return nullptr;
    }

    std::vector<VkBufferImageCopy> bufferCopyRegions = { };
    for (uint8_t face = 0; face < 6; ++face) {
        for (uint8_t level = 0; level < (uint8_t) info.mipLevels; ++level) {
            uint64_t offset = GetDataSize(info.width, info.height, level);

            if (face != 0) {
                offset += GetImageSize(info.width, info.height, level, face);
            }

            VkBufferImageCopy bufferCopyRegion = {};
            bufferCopyRegion.imageSubresource.aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT;
            bufferCopyRegion.imageSubresource.mipLevel       = level;
            bufferCopyRegion.imageSubresource.baseArrayLayer = face;
            bufferCopyRegion.imageSubresource.layerCount     = 1;
            bufferCopyRegion.imageOffset.x                   = 0;
            bufferCopyRegion.imageOffset.y                   = 0;
            bufferCopyRegion.imageOffset.z                   = 0;
            bufferCopyRegion.imageExtent.width               = info.width >> level;
            bufferCopyRegion.imageExtent.height              = info.height >> level;
            bufferCopyRegion.imageExtent.depth               = 1;
            bufferCopyRegion.bufferOffset                    = offset;
            bufferCopyRegions.emplace_back(bufferCopyRegion);
        }
    }

    auto copyCmd = Types::CmdBuffer::BeginSingleTime(info.pDevice, info.pPool);

    texture->m_image.TransitionImageLayout(VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, copyCmd);

    {
        if (!copyCmd->IsBegin())
            copyCmd->Begin(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);

        /// Copy the cube map faces from the staging buffer to the optimal tiled image
        vkCmdCopyBufferToImage(
                *copyCmd,
                *info.pStagingBuffer,
                texture->m_image,
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                static_cast<uint32_t>(bufferCopyRegions.size()),
                bufferCopyRegions.data()
        );
    }

    texture->m_image.TransitionImageLayout(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, copyCmd);

    //!=================================================================================================================

    delete copyCmd;

    //!=================================================================================================================

    texture->m_view = Tools::CreateImageView(texture->m_image, texture->m_image.GetAspect(), VK_IMAGE_VIEW_TYPE_CUBE, 0);

    if (texture->m_view == VK_NULL_HANDLE) {
        VK_ERROR("Texture::LoadCubeMap() : failed to create image view!");
        return nullptr;
    }

    //!=================================================================================================================

    /// TODO: custom sampler address mode

    texture->m_sampler = Tools::CreateSampler(
        texture->m_loadInfo.pDevice,
        texture->m_loadInfo.mipLevels,
        texture->m_loadInfo.filter /** min filter */,
        texture->m_loadInfo.filter /** mag filter */,
        VK_SAMPLER_ADDRESS_MODE_REPEAT,
        VK_COMPARE_OP_NEVER
    );

    if (texture->m_sampler == VK_NULL_HANDLE) {
        VK_ERROR("Texture::Create() : LoadCubeMap to create sampler image!");
        return nullptr;
    }

    //!=================================================================================================================

    //! make a texture descriptor
    texture->m_descriptor = {
            texture->m_sampler,
            texture->m_view,
            texture->m_image.GetLayout()
    };
    return texture;
}

EvoVulkan::Types::Texture* EvoVulkan::Types::Texture::Load(TextureLoadInfo info, const uint8_t* pixels)
{
    EVK_TRACY_ZONE;

    if (info.imageSize == 0) {
        VK_HALT("Texture::Load() : image size is 0!");
        return nullptr;
    }

    if (info.width == 0 || info.height == 0) {
        VK_HALT("Texture::Load() : invalid texture! \n\tWidth: " + std::to_string(info.width) + "\n\tHeight: " + std::to_string(info.height));
        return nullptr;
    }

    if (!pixels) {
        VK_HALT("Texture::Load() : pixels is nullptr!");
        return nullptr;
    }

    if (!info.pDevice->IsSupportLinearBlitting(info.format) && info.filter == VK_FILTER_LINEAR) {
        VK_WARN("Texture::Load() : device does not support linear blitting!");
        info.filter = VK_FILTER_NEAREST;
    }

    VK_LOG("Texture::Load() : loading new texture... \n\tWidth: " +
           std::to_string(info.width) + "\n\tHeight: " +
           std::to_string(info.height) + "\n\tMip levels: " +
           std::to_string(info.mipLevels) + "\n\tCPU usage: " + std::string(info.cpuUsage ? "True" : "False"));

    const int32_t maxMip = static_cast<int32_t>(std::floor(std::log2(std::max(std::max(info.width, info.height), 1)))) + 1;
    if (info.mipLevels > maxMip) {
        VK_ERROR("Texture::Load() : requested mip levels (" + std::to_string(info.mipLevels) + ") is greater than maximum possible (" + std::to_string(maxMip) + "). Setting mip levels to " + std::to_string(maxMip) + ".");
        return nullptr;
    }

    if (info.arrayLayers > 0 && (info.preparedMipChain || Tools::IsBlockCompressedFormat(info.format))) {
        VK_ERROR("Texture::Load() : texture arrays support only uncompressed data without a prepared mip chain!");
        return nullptr;
    }

    auto&& pTexture = new Texture();
    {
        pTexture->m_canBeDestroyed    = true;
        pTexture->m_cubeMap           = false;
        pTexture->m_loadInfo          = info;
    }

    info.pStagingBuffer->Reserve(info.imageSize);
    info.pStagingBuffer->CopyToDevice((void*)pixels, info.imageSize, true);
    if (!pTexture->Create(info.pStagingBuffer)) {
        VK_ERROR("Texture::Load() : failed to create!");
        return nullptr;
    }

    return pTexture;
}

bool EvoVulkan::Types::Texture::Create(EvoVulkan::Types::VmaBuffer *stagingBuffer) {
    EVK_TRACY_ZONE;

    const bool isArray = m_loadInfo.arrayLayers > 0;
    const uint32_t layersCount = isArray ? m_loadInfo.arrayLayers : 1;

    auto&& imageCI = Types::ImageCreateInfo(
        m_loadInfo.pAllocator, m_loadInfo.pPool,
        m_loadInfo.width, m_loadInfo.height, 1,
        VK_IMAGE_ASPECT_COLOR_BIT,
        m_loadInfo.format,
        VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT /** usage */,
        1 /** sample count */,
        m_loadInfo.cpuUsage /** cpu usage */,
        m_loadInfo.mipLevels,
        layersCount
    );

    if (!(m_image = Types::Image::Create(imageCI)).Valid()) {
        VK_ERROR("Texture::Create() : failed to create image!");
        return false;
    }

    auto&& copyCmd = Types::CmdBuffer::BeginSingleTime(m_loadInfo.pDevice, m_loadInfo.pPool);

    m_image.TransitionImageLayout(VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, copyCmd);

    if (isArray) {
        if (!copyCmd->IsBegin() && !copyCmd->Begin(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT)) {
            VK_ERROR("Texture::Create() : failed to begin command buffer!");
            return false;
        }

        const VkDeviceSize layerSize = m_loadInfo.imageSize / layersCount;

        std::vector<VkBufferImageCopy> regions(layersCount);
        for (uint32_t layer = 0; layer < layersCount; ++layer) {
            VkBufferImageCopy& region = regions[layer];
            region = {};
            region.bufferOffset = layerSize * layer;
            region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            region.imageSubresource.mipLevel = 0;
            region.imageSubresource.baseArrayLayer = layer;
            region.imageSubresource.layerCount = 1;
            region.imageExtent = { static_cast<uint32_t>(m_loadInfo.width), static_cast<uint32_t>(m_loadInfo.height), 1 };
        }

        vkCmdCopyBufferToImage(*copyCmd, *stagingBuffer, m_image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, static_cast<uint32_t>(regions.size()), regions.data());
    }
    else {
        Tools::CopyBufferToImage(copyCmd, *stagingBuffer, m_image, m_loadInfo.width, m_loadInfo.height, m_loadInfo.mipLevels, m_image.GetFormat(), false, m_loadInfo.preparedMipChain);
    }

    if (m_loadInfo.mipLevels != 1) {
        if (m_loadInfo.preparedMipChain || Tools::IsBlockCompressedFormat(m_image.GetFormat())) {
            /// do nothing
        }
        else if (!GenerateMipmaps(this, copyCmd)) {
            VK_ERROR("Texture::Create() : failed to generate mip maps!");
            return false;
        }
    }

    if (!m_loadInfo.preparedMipChain && m_loadInfo.mipLevels == 1 && !Tools::IsBlockCompressedFormat(m_image.GetFormat())) {
        m_image.TransitionImageLayout(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, copyCmd);
    }
    else {
        m_image.SetLayout(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }

    //!=================================================================================================================

    delete copyCmd;

    //!=================================================================================================================

    VkImageViewType viewType = VK_IMAGE_VIEW_TYPE_2D;
    if (m_cubeMap) {
        viewType = VK_IMAGE_VIEW_TYPE_CUBE;
    }
    else if (isArray) {
        viewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
    }

    m_view = Tools::CreateImageView(m_image, m_image.GetAspect(), viewType, 0);

    if (m_view == VK_NULL_HANDLE) {
        VK_ERROR("Texture::Create() : failed to create image view!");
        return false;
    }

    //!=================================================================================================================

    m_sampler = Tools::CreateSampler(
        m_loadInfo.pDevice,
        m_loadInfo.mipLevels,
        m_loadInfo.filter /** min filter */,
        m_loadInfo.filter /** mag filter */,
        m_loadInfo.addressMode,
        VK_COMPARE_OP_NEVER
    );

    if (m_sampler == VK_NULL_HANDLE) {
        VK_ERROR("Texture::Create() : failed to create sampler image!");
        return false;
    }

    //!=================================================================================================================

    //! make a texture descriptor
    m_descriptor = {
        m_sampler,
        m_view,
        m_image.GetLayout()
    };

    return true;
}

bool EvoVulkan::Types::Texture::GenerateMipmaps(
    EvoVulkan::Types::Texture *texture,
    EvoVulkan::Types::CmdBuffer *singleBuffer)
{
    if (!singleBuffer->IsBegin() && !singleBuffer->Begin(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT)) {
        VK_ERROR("Texture::GenerateMipmaps() : failed to begin command buffer!");
        return false;
    }

    int32_t mipWidth  = texture->m_loadInfo.width;
    int32_t mipHeight = texture->m_loadInfo.height;

    const uint32_t layersCount = texture->m_loadInfo.arrayLayers > 0 ? texture->m_loadInfo.arrayLayers : 1;

    VkImageSubresourceRange subresourceRange = {
        .aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT,
        .baseMipLevel   = 0, // default
        .levelCount     = 1,
        .baseArrayLayer = 0,
        .layerCount     = layersCount
    };

    for (uint32_t i = 1; i < texture->m_loadInfo.mipLevels; i++) {
        subresourceRange.baseMipLevel = i - 1;

        Tools::Insert::ImageMemoryBarrier(
            *singleBuffer,
            texture->m_image,
            VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
            VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
            subresourceRange
        );

        {
            VkImageBlit blit{};
            blit.srcOffsets[0] = {0, 0, 0};
            blit.srcOffsets[1] = {mipWidth, mipHeight, 1};
            blit.srcSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            blit.srcSubresource.mipLevel = i - 1;
            blit.srcSubresource.baseArrayLayer = 0;
            blit.srcSubresource.layerCount = layersCount;
            blit.dstOffsets[0] = {0, 0, 0};
            blit.dstOffsets[1] = { mipWidth > 1 ? mipWidth / 2 : 1, mipHeight > 1 ? mipHeight / 2 : 1, 1 };
            blit.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            blit.dstSubresource.mipLevel = i;
            blit.dstSubresource.baseArrayLayer = 0;
            blit.dstSubresource.layerCount = layersCount;

            vkCmdBlitImage(*singleBuffer,
                           texture->m_image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                           texture->m_image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                           1, &blit,
                           VK_FILTER_LINEAR);
        }

        Tools::Insert::ImageMemoryBarrier(
            *singleBuffer,
            texture->m_image,
            VK_ACCESS_TRANSFER_READ_BIT, VK_ACCESS_SHADER_READ_BIT,
            VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
            subresourceRange
        );

        if (mipWidth > 1)  mipWidth  /= 2;
        if (mipHeight > 1) mipHeight /= 2;
    }

    subresourceRange.baseMipLevel = texture->m_loadInfo.mipLevels - 1;
    Tools::Insert::ImageMemoryBarrier(
        *singleBuffer,
        texture->m_image,
        VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
        subresourceRange
    );

    return singleBuffer->End();
}

EvoVulkan::Types::DescriptorSet EvoVulkan::Types::Texture::GetDescriptorSet(VkDescriptorSetLayout layout) {
    EVK_TRACY_ZONE;

    if (!m_loadInfo.pDescriptorManager) {
        VK_HALT("Texture::GetDescriptorSet() : texture have not descriptor manager!");
        return Types::DescriptorSet();
    }

    //if (m_image.GetLayout() != VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
    //    VK_ERROR("Texture::GetDescriptorSet() : texture image layout is not VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL!");
    //}

    if (m_descriptorSet == VK_NULL_HANDLE) {
        static const DescriptorPool::RequestTypes type = {
                VkDescriptorType::VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER
        };

        m_descriptorSet = m_loadInfo.pDescriptorManager->AllocateDescriptorSet(layout, type);

        auto writer = EvoVulkan::Tools::Initializers::WriteDescriptorSet(
                m_descriptorSet,
                VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                0, this->GetDescriptorRef());

        vkUpdateDescriptorSets(*m_loadInfo.pDevice, 1, &writer, 0, nullptr);
    }

    return m_descriptorSet;
}

EvoVulkan::Types::Texture::RGBAPixel EvoVulkan::Types::Texture::GetPixel(uint32_t x, uint32_t y, uint32_t z) const {
    EVK_TRACY_ZONE;

    const uint8_t channels = Tools::GetPixelChannelsCount(m_loadInfo.format);
    const uint8_t pixelTypeSize = Tools::GetPixelTypeSize(m_loadInfo.format);
    if (channels * pixelTypeSize == 0) {
        VK_ERROR("Texture::GetPixel() : unsupported format! Format: " + Tools::Convert::format_to_string(m_loadInfo.format));
        return {};
    }

    if (!(m_image.GetInfo().usage & VK_IMAGE_USAGE_TRANSFER_SRC_BIT)) {
        VK_ERROR("Texture::GetPixel() : image does not support VK_IMAGE_USAGE_TRANSFER_SRC_BIT!");
        return {};
    }

    if (x >= m_image.GetInfo().width || y >= m_image.GetInfo().height || z >= m_image.GetInfo().depth) {
        VK_ERROR("Texture::GetPixel() : incorrect pixel position! Width: " + std::to_string(m_image.GetInfo().width) +
                 " Height: " + std::to_string(m_image.GetInfo().height) + " Depth: " + std::to_string(m_image.GetInfo().depth));
        return {};
    }

    auto&& copyCmd = EvoVulkan::Types::CmdBuffer::BeginSingleTime(m_loadInfo.pDevice, m_loadInfo.pPool);

    auto&& pBuffer = VmaBuffer::Create(
        m_loadInfo.pAllocator,
        VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        VMA_MEMORY_USAGE_CPU_ONLY,
        pixelTypeSize * channels
    );

    VkBufferImageCopy bufferCopyRegion;
    bufferCopyRegion.bufferOffset = 0;
    bufferCopyRegion.bufferRowLength = 0;
    bufferCopyRegion.bufferImageHeight = 0;
    bufferCopyRegion.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    bufferCopyRegion.imageSubresource.layerCount = 1;
    bufferCopyRegion.imageSubresource.baseArrayLayer = 0;
    bufferCopyRegion.imageSubresource.mipLevel = 0;
    bufferCopyRegion.imageOffset.x = x;
    bufferCopyRegion.imageOffset.y = y;
    bufferCopyRegion.imageOffset.z = z;
    bufferCopyRegion.imageExtent.width = 1;
    bufferCopyRegion.imageExtent.height = 1;
    bufferCopyRegion.imageExtent.depth = 1;

    const auto layout = m_image.GetLayout();

    m_image.TransitionImageLayout(VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, copyCmd);

    if (!copyCmd->IsBegin()) {
        copyCmd->Begin(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);
    }

    {
        EVK_TRACY_ZONE_N("vkCmdCopyImageToBuffer");
        vkCmdCopyImageToBuffer(
                *copyCmd,
                m_image,
                VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                *pBuffer,
                1,
                &bufferCopyRegion
        );
    }

    m_image.TransitionImageLayout(layout, copyCmd);

    copyCmd->End();
    delete copyCmd;

    RGBAPixel pixel = {};

    const auto&& GetPixelValue = [pixelTypeSize](void* pData, uint8_t offset) -> int64_t {
        switch (pixelTypeSize) {
            case 1: return ((uint8_t*)pData)[offset];
            case 2: return ((uint16_t*)pData)[offset];
            case 4: return ((uint32_t*)pData)[offset];
            case 8: return ((uint64_t*)pData)[offset];
            default:
                return 0;
        }
    };

    if (auto&& pData = pBuffer->MapData()) {
        if (channels >= 1) { pixel.r = GetPixelValue(pData, 0); }
        if (channels >= 2) { pixel.g = GetPixelValue(pData, 1); }
        if (channels >= 3) { pixel.b = GetPixelValue(pData, 2); }
        if (channels >= 4) { pixel.a = GetPixelValue(pData, 3); }
        pBuffer->Unmap();
    }

    delete pBuffer;

    return pixel;
}

EvoVulkan::Types::Texture* EvoVulkan::Types::Texture::Clone() const {
    EVK_TRACY_ZONE;

    auto&& pTexture = new Texture();
    {
        pTexture->m_canBeDestroyed    = false;
        pTexture->m_isClone           = true;
        pTexture->m_cubeMap           = m_cubeMap;
        pTexture->m_loadInfo          = m_loadInfo;
        pTexture->m_image             = m_image.Copy();
        pTexture->m_sampler           = m_sampler;
        pTexture->m_view              = m_view;
        pTexture->m_descriptorSet     = m_descriptorSet;
        pTexture->m_descriptor        = m_descriptor;
    }

    return pTexture;
}

