//
// Created by Nikita on 12.04.2021.
//

#include <EvoVulkan/Types/Surface.h>
#include <EvoVulkan/Tools/VulkanDebug.h>
#include <EvoVulkan/Types/Device.h>

namespace EvoVulkan::Types {
    Surface::~Surface() {
        VK_LOG("Surface::Destroy() : destroy vulkan surface...");

        if (m_surface) {
            vkDestroySurfaceKHR(m_instance, m_surface, nullptr);
            m_surface = VK_NULL_HANDLE;
        }
    }

    Surface* Surface::Create(VkSurfaceKHR surface, VkInstance instance, void* pWindowHandle) {
        auto&& pSurface = new Surface();

        pSurface->m_surface = surface;
        pSurface->m_instance = instance;
        pSurface->m_windowHandle = pWindowHandle;

        return pSurface;
    }

    bool Surface::Replace(VkSurfaceKHR surface, void* pWindowHandle, const Device* pDevice) {
        if (m_surface) {
            vkDestroySurfaceKHR(m_instance, m_surface, nullptr);
        }

        m_surface = surface;
        m_windowHandle = pWindowHandle;
        m_surfaceFormats.clear();

        return surface == VK_NULL_HANDLE || Init(pDevice);
    }

    bool Surface::Init(const Device* pDevice) {
        VK_GRAPH("Surface::Init() : initializing vulkan surface...");

        m_surfaceFormats.clear();

        uint32_t formatsCount = 0;
        if (vkGetPhysicalDeviceSurfaceFormatsKHR(*pDevice, m_surface, &formatsCount, nullptr) != VK_SUCCESS || formatsCount == 0) {
            VK_ERROR("Surface::Init() : failed to get surface formats count!");
            return false;
        }

        m_surfaceFormats.resize(formatsCount);
        if (vkGetPhysicalDeviceSurfaceFormatsKHR(*pDevice, m_surface, &formatsCount, m_surfaceFormats.data()) != VK_SUCCESS) {
            VK_ERROR("Surface::Init() : failed to get surface formats!");
            m_surfaceFormats.clear();
            return false;
        }

        return true;
    }

    bool Surface::IsReady() const {
        return m_surface != VK_NULL_HANDLE && !m_surfaceFormats.empty();
    }
}
