//
// Created by Nikita on 12.04.2021.
//

#ifndef EVOVULKAN_SURFACE_H
#define EVOVULKAN_SURFACE_H

#include <EvoVulkan/Types/Base/VulkanObject.h>

namespace EvoVulkan::Types {
    class Device;

    class DLL_EVK_EXPORT Surface : public IVkObject {
    private:
        Surface() = default;

    public:
        ~Surface() override;

        static Surface* Create(VkSurfaceKHR surface, VkInstance instance, void* pWindowHandle);

        operator VkSurfaceKHR() const { return m_surface; }

    public:
        bool Init(const Device* pDevice);
        bool Replace(VkSurfaceKHR surface, void* pWindowHandle, const Device* pDevice);

        EVK_NODISCARD bool IsReady() const override;
        EVK_NODISCARD const SR_UTILS_NS::Vector<VkSurfaceFormatKHR>& GetSurfaceFormats() const { return m_surfaceFormats; }
        EVK_NODISCARD void* GetHandle() const { return m_windowHandle; }

    private:
        VkSurfaceKHR m_surface = VK_NULL_HANDLE;
        VkInstance m_instance = VK_NULL_HANDLE;
        void* m_windowHandle = nullptr;

        SR_UTILS_NS::Vector<VkSurfaceFormatKHR> m_surfaceFormats;

    };
}

#endif //EVOVULKAN_SURFACE_H
