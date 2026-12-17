//
// Created by Nikita on 11.06.2021.
//

#ifndef SR_ENGINE_MULTISAMPLETARGET_H
#define SR_ENGINE_MULTISAMPLETARGET_H

#include <EvoVulkan/Types/Device.h>
#include <EvoVulkan/Types/Image.h>

namespace EvoVulkan::Memory {
    class Allocator;
}

namespace EvoVulkan::Types {
    class CmdPool;

    class DLL_EVK_EXPORT MultisampleTarget : public Tools::NonCopyable {
        struct Target {
            Image m_image;
            VkImageView m_view = VK_NULL_HANDLE;
        };

    private:
        MultisampleTarget() = default;
        ~MultisampleTarget() override = default;

    public:
        static MultisampleTarget* Create(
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
        );

    public:
        void Destroy();
        void Free() { delete this; }

        bool ReCreate(uint32_t width, uint32_t height);
        void SetSampleCount(uint8_t sampleCount) { m_sampleCount = sampleCount; }

        /// VK_NULL_HANDLE without multisampling
        EVK_NODISCARD VkImageView GetResolve(uint32_t id) const noexcept;
        EVK_NODISCARD VkImageView GetDepth() const noexcept { return m_depth.m_view; }

    private:
        bool CreateTarget(Target& target, VkFormat format, VkImageAspectFlags aspect, VkImageUsageFlags usage) const;
        void DestroyTarget(Target& target) const;

    private:
        Device* m_device = nullptr;
        Memory::Allocator* m_allocator = nullptr;
        CmdPool* m_cmdPool = nullptr;

        VkFormat m_depthFormat = VK_FORMAT_UNDEFINED;
        VkImageAspectFlags m_depthAspect = 0;

        uint32_t m_width = 0;
        uint32_t m_height = 0;
        uint32_t m_layersCount = 0;
        uint8_t m_sampleCount = 0;

        SR_UTILS_NS::Vector<VkFormat> m_formats;

        SR_UTILS_NS::Vector<Target> m_resolves;
        Target m_depth;

    };
}

#endif //SR_ENGINE_MULTISAMPLETARGET_H
