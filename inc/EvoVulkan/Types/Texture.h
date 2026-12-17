//
// Created by Nikita on 09.05.2021.
//

#ifndef EVOVULKAN_TEXTURE_H
#define EVOVULKAN_TEXTURE_H

#include <EvoVulkan/Types/Image.h>

namespace EvoVulkan::Complexes {
    class FrameBuffer;
}

namespace EvoVulkan::Types {
    class VmaBuffer;
    class Device;
    class CmdPool;
    class CmdBuffer;

    struct TextureLoadInfo {
        Device* pDevice = nullptr;
        Memory::Allocator* pAllocator = nullptr;
        VmaBuffer* pStagingBuffer = nullptr;
        CmdPool* pPool = nullptr;
        VkFormat format = VK_FORMAT_UNDEFINED;
        uint32_t width = 0;
        uint32_t height = 0;
        uint64_t imageSize = 0;
        /// 0 - полная цепочка
        uint32_t mipLevels = 0;
        /// 0 - обычная 2D-текстура; иначе массив: слои лежат в pixels подряд, только нулевой мип, вид 2D_ARRAY
        uint32_t arrayLayers = 0;
        VkFilter filter = VK_FILTER_MAX_ENUM;
        VkSamplerAddressMode addressMode = VK_SAMPLER_ADDRESS_MODE_REPEAT;
        bool cpuUsage = false;
        bool preparedMipChain = false;
    };

    class DLL_EVK_EXPORT Texture : public Tools::NonCopyable {
        friend class EvoVulkan::Complexes::FrameBuffer;
    public:
        struct RGBAPixel {
            uint64_t r, g, b, a;
        };

    private:
        Texture() = default;

    public:
        ~Texture() override;

        /// imageSize is ignored: every side is width * height pixels of four bytes
        static Texture* LoadCubeMap(TextureLoadInfo info, const std::array<const uint8_t*, 6>& sides);
        static Texture* Load(TextureLoadInfo info, const uint8_t* pPixels);

    public:
        EVK_NODISCARD RGBAPixel GetPixel(uint32_t x, uint32_t y, uint32_t z) const;
        /// The clone refers to the resources of this texture and does not own them
        EVK_NODISCARD Texture* Clone() const;

        EVK_NODISCARD VkDescriptorImageInfo* GetDescriptorRef() noexcept { return &m_descriptor; }
        EVK_NODISCARD VkSampler GetSampler() const { return m_descriptor.sampler; }
        EVK_NODISCARD VkImageView GetImageView() const { return m_descriptor.imageView; }
        EVK_NODISCARD VkImageLayout GetLayout() const { return m_image.GetLayout(); }
        EVK_NODISCARD const Image& GetImage() const { return m_image; }
        EVK_NODISCARD uint32_t GetWidth() const { return m_loadInfo.width; }
        EVK_NODISCARD uint32_t GetHeight() const { return m_loadInfo.height; }

    private:
        /// Pixels must already be in the staging buffer, layers go one after another
        static Texture* CreateFromStaging(const TextureLoadInfo& info, VkImageViewType viewType, uint32_t layersCount);

        bool Create(VkImageViewType viewType, uint32_t layersCount);
        bool Upload(uint32_t layersCount);
        void GenerateMipmaps(VkCommandBuffer commandBuffer, uint32_t layersCount) const;

    private:
        Image m_image;
        VkDescriptorImageInfo m_descriptor = { };
        TextureLoadInfo m_loadInfo;

        bool m_isOwner = false;

    };
}

#endif //EVOVULKAN_TEXTURE_H
