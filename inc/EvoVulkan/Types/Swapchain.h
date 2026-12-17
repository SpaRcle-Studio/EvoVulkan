//
// Created by Nikita on 12.04.2021.
//

#ifndef EVOVULKAN_SWAPCHAIN_H
#define EVOVULKAN_SWAPCHAIN_H

#include <EvoVulkan/Types/Base/VulkanObject.h>

namespace EvoVulkan::Types {
    class Device;
    class Surface;

    struct SwapChainBuffer {
        /// owned by the swapchain
        VkImage m_image = VK_NULL_HANDLE;
        VkImageView m_view = VK_NULL_HANDLE;
    };

    class DLL_EVK_EXPORT Swapchain : public IVkObject {
    protected:
        Swapchain() = default;

    public:
        ~Swapchain() override;

        static Swapchain* Create(
            VkInstance instance,
            Surface* pSurface,
            Device* pDevice,
            bool vsync,
            uint32_t width,
            uint32_t height,
            uint32_t imagesCount
        );

    public:
        bool ReSetup(uint32_t width, uint32_t height, uint32_t countImages);
        void ReleaseSurface();
        bool ResumeSurface(uint32_t width, uint32_t height, uint32_t countImages);

        void SetVSync(bool vsync);

        EVK_NODISCARD bool SurfaceIsAvailable() const;
        EVK_NODISCARD bool IsReady() const override;
        EVK_NODISCARD bool IsVSyncEnabled() const { return m_vsync; }
        EVK_NODISCARD bool IsDirty() const { return m_dirty; }
        EVK_NODISCARD uint32_t GetSurfaceWidth() const { return m_surfaceWidth; }
        EVK_NODISCARD uint32_t GetSurfaceHeight() const { return m_surfaceHeight; }
        EVK_NODISCARD VkFormat GetColorFormat() const { return m_colorFormat; }
        EVK_NODISCARD const SR_UTILS_NS::Vector<SwapChainBuffer>& GetBuffers() const { return m_buffers; }
        EVK_NODISCARD uint32_t GetCountImages() const { return static_cast<uint32_t>(m_buffers.size()); }

    public:
        /// Waits without a timeout until an image is available (on Android - not longer than 100 ms)
        VkResult AcquireNextImage(VkSemaphore presentCompleteSemaphore, uint32_t* pImageIndex) const;

        /// waitSemaphore may be VK_NULL_HANDLE
        VkResult QueuePresent(VkQueue queue, uint32_t imageIndex, VkSemaphore waitSemaphore) const;

    private:
        bool InitFormats();

        bool CreateBuffers();
        void DestroyBuffers();

    private:
        VkSwapchainKHR m_swapchain = VK_NULL_HANDLE;
        VkInstance m_instance = VK_NULL_HANDLE;
        Device* m_device = nullptr;
        Surface* m_surface = nullptr;

        /// VK_PRESENT_MODE_MAX_ENUM_KHR - has to be chosen at the next setup
        VkPresentModeKHR m_presentMode = VK_PRESENT_MODE_MAX_ENUM_KHR;

        VkFormat m_colorFormat = VK_FORMAT_UNDEFINED;
        VkColorSpaceKHR m_colorSpace = VK_COLOR_SPACE_MAX_ENUM_KHR;

        SR_UTILS_NS::Vector<SwapChainBuffer> m_buffers;

        uint32_t m_surfaceWidth = 0;
        uint32_t m_surfaceHeight = 0;

        bool m_vsync = false;
        bool m_dirty = false;

    };
}

#endif //EVOVULKAN_SWAPCHAIN_H
