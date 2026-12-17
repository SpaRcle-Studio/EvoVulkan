//
// Created by Nikita on 12.04.2021.
//

#include <EvoVulkan/Types/Swapchain.h>

#include <EvoVulkan/Tools/VulkanHelper.h>
#include <EvoVulkan/Tools/VulkanDebug.h>
#include <EvoVulkan/Tools/VulkanInitializers.h>

#include <EvoVulkan/Types/Device.h>
#include <EvoVulkan/Types/Surface.h>

namespace EvoVulkan::Types {
    Swapchain::~Swapchain() {
        VK_LOG("Swapchain::Destroy() : destroy vulkan swapchain...");

        if (m_swapchain) {
            vkDeviceWaitIdle(*m_device);
        }

        ReleaseSurface();
    }

    Swapchain* Swapchain::Create(
        VkInstance instance,
        Surface* pSurface,
        Device* pDevice,
        bool vsync,
        uint32_t width,
        uint32_t height,
        uint32_t imagesCount
    ) {
        EVK_TRACY_ZONE;
        VK_GRAPH("Swapchain::Create() : creating vulkan swapchain...");

        if (!pSurface->IsReady()) {
            VK_ERROR("Swapchain::Create() : surface isn't ready!");
            return nullptr;
        }

        auto&& pSwapchain = new Swapchain();
        pSwapchain->m_instance = instance;
        pSwapchain->m_device = pDevice;
        pSwapchain->m_surface = pSurface;
        pSwapchain->m_vsync = vsync;

        if (!pSwapchain->InitFormats()) {
            VK_ERROR("Swapchain::Create() : failed to init formats!");
            delete pSwapchain;
            return nullptr;
        }

        if (!pSwapchain->ReSetup(width, height, imagesCount)) {
            VK_ERROR("Swapchain::Create() : failed to setup swapchain!");
            delete pSwapchain;
            return nullptr;
        }

        VK_GRAPH("Swapchain::Create() : swapchain successfully created!");

        return pSwapchain;
    }

    void Swapchain::ReleaseSurface() {
        DestroyBuffers();

        if (m_swapchain) {
            vkDestroySwapchainKHR(*m_device, m_swapchain, nullptr);
            m_swapchain = VK_NULL_HANDLE;
        }

        m_surfaceWidth = 0;
        m_surfaceHeight = 0;
        m_presentMode = VK_PRESENT_MODE_MAX_ENUM_KHR;
        m_dirty = false;
    }

    bool Swapchain::ResumeSurface(uint32_t width, uint32_t height, uint32_t countImages) {
        return InitFormats() && ReSetup(width, height, countImages);
    }

    bool Swapchain::ReSetup(uint32_t width, uint32_t height, uint32_t countImages) {
        EVK_TRACY_ZONE;

        constexpr uint32_t undefinedExtent = UINT32_MAX;

        if (width == 0 || height == 0 || width == undefinedExtent || height == undefinedExtent) {
            VK_HALT("Swapchain::ReSetup() : invalid surface size: {}x{}", width, height);
            return false;
        }

        VkSurfaceCapabilitiesKHR surfaceCapabilities = {};
        {
            EVK_TRACY_ZONE_N("vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
            if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(*m_device, *m_surface, &surfaceCapabilities) != VK_SUCCESS) {
                VK_ERROR("Swapchain::ReSetup() : failed to get physical device surface capabilities!");
                return false;
            }
        }

        const VkExtent2D minExtent = surfaceCapabilities.minImageExtent;
        const VkExtent2D maxExtent = surfaceCapabilities.maxImageExtent;
        if (width < minExtent.width || width > maxExtent.width || height < minExtent.height || height > maxExtent.height) {
            VK_ERROR("Swapchain::ReSetup() : requested size {}x{} is outside of the valid range from {}x{} to {}x{}!",
                width, height, minExtent.width, minExtent.height, maxExtent.width, maxExtent.height);
            return false;
        }

        /// Wayland leaves the size to the application, Android scales images to the surface
    #ifndef EVK_ANDROID
        const VkExtent2D currentExtent = surfaceCapabilities.currentExtent;
        const bool isExtentDefined = currentExtent.width != undefinedExtent && currentExtent.height != undefinedExtent;
        if (isExtentDefined && (currentExtent.width != width || currentExtent.height != height)) {
            VK_HALT("Swapchain::ReSetup() : swapchain size is different!\n\tSurface: {}x{}\n\tWindow: {}x{}",
                currentExtent.width, currentExtent.height, width, height);
            return false;
        }
    #endif

        if (m_presentMode == VK_PRESENT_MODE_MAX_ENUM_KHR) {
            m_presentMode = Tools::GetPresentMode(*m_device, *m_surface, m_vsync);
            VK_GRAPH("Swapchain::ReSetup() : present mode: {}", Tools::Convert::PresentModeToString(m_presentMode));
        }

        uint32_t minImageCount = EVK_MAX(surfaceCapabilities.minImageCount, countImages);
        if (surfaceCapabilities.maxImageCount > 0) {
            minImageCount = EVK_MIN(minImageCount, surfaceCapabilities.maxImageCount);
        }

        VkCompositeAlphaFlagBitsKHR compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        for (const auto compositeAlphaFlag : {
            VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
            VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
            VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
            VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR
        }) {
            if (surfaceCapabilities.supportedCompositeAlpha & compositeAlphaFlag) {
                compositeAlpha = compositeAlphaFlag;
                break;
            }
        }

        constexpr VkImageUsageFlags transferUsage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;

        const std::array queueFamilies = {
            static_cast<uint32_t>(m_device->GetQueues()->GetGraphicsIndex()),
            static_cast<uint32_t>(m_device->GetQueues()->GetPresentIndex())
        };
        const bool isShared = queueFamilies[0] != queueFamilies[1];

        const VkSwapchainKHR oldSwapchain = m_swapchain;

        VkSwapchainCreateInfoKHR createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
        createInfo.surface = *m_surface;
        createInfo.minImageCount = minImageCount;
        createInfo.imageFormat = m_colorFormat;
        createInfo.imageColorSpace = m_colorSpace;
        createInfo.imageExtent = { width, height };
        createInfo.imageArrayLayers = 1;
        createInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | (surfaceCapabilities.supportedUsageFlags & transferUsage);
        createInfo.imageSharingMode = isShared ? VK_SHARING_MODE_CONCURRENT : VK_SHARING_MODE_EXCLUSIVE;
        createInfo.queueFamilyIndexCount = isShared ? static_cast<uint32_t>(queueFamilies.size()) : 0;
        createInfo.pQueueFamilyIndices = isShared ? queueFamilies.data() : nullptr;
        createInfo.preTransform = (surfaceCapabilities.supportedTransforms & VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR)
            ? VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR
            : surfaceCapabilities.currentTransform;
        createInfo.compositeAlpha = compositeAlpha;
        createInfo.presentMode = m_presentMode;
        createInfo.clipped = VK_TRUE;
        createInfo.oldSwapchain = oldSwapchain;

        VkSwapchainKHR newSwapchain = VK_NULL_HANDLE;
        VkResult result = VK_SUCCESS;
        {
            EVK_TRACY_ZONE_N("vkCreateSwapchainKHR");
            result = vkCreateSwapchainKHR(*m_device, &createInfo, nullptr, &newSwapchain);
        }

        /// the old swapchain is retired even if the creation of the new one has failed
        DestroyBuffers();
        if (oldSwapchain != VK_NULL_HANDLE) {
            EVK_TRACY_ZONE_N("vkDestroySwapchainKHR");
            vkDestroySwapchainKHR(*m_device, oldSwapchain, nullptr);
        }
        m_swapchain = result == VK_SUCCESS ? newSwapchain : VK_NULL_HANDLE;

        if (result != VK_SUCCESS) {
            VK_ERROR("Swapchain::ReSetup() : failed to create swapchain!\n\tResult: {}\n\tReason: {}",
                Tools::Convert::result_to_string(result), Tools::Convert::result_to_description(result));
            if (result == VK_ERROR_DEVICE_LOST) {
                m_device->OnDeviceLost();
            }
            return false;
        }

        if (!CreateBuffers()) {
            VK_ERROR("Swapchain::ReSetup() : failed to create buffers!");
            return false;
        }

        m_surfaceWidth = width;
        m_surfaceHeight = height;
        m_dirty = false;

        if (oldSwapchain == VK_NULL_HANDLE) {
            VK_GRAPH("Swapchain::ReSetup() : swapchain is created.\n\tSize: {}x{}\n\tImages count: {}, requested {}, supported from {} to {}",
                width, height, GetCountImages(), countImages, surfaceCapabilities.minImageCount, surfaceCapabilities.maxImageCount);
        }

        return true;
    }

    bool Swapchain::IsReady() const {
        return m_swapchain != VK_NULL_HANDLE &&
               m_instance != VK_NULL_HANDLE &&
               m_device && m_surface &&
               m_presentMode != VK_PRESENT_MODE_MAX_ENUM_KHR &&
               m_colorFormat != VK_FORMAT_UNDEFINED &&
               m_colorSpace != VK_COLOR_SPACE_MAX_ENUM_KHR;
    }

    bool Swapchain::InitFormats() {
        auto&& surfaceFormats = m_surface->GetSurfaceFormats();
        if (surfaceFormats.empty()) {
            VK_ERROR("Swapchain::InitFormats() : surface has no formats!");
            return false;
        }

        const auto find = [&surfaceFormats](VkFormat format) {
            return surfaceFormats.find_if([format](const VkSurfaceFormatKHR& surfaceFormat) {
                return surfaceFormat.format == format;
            });
        };

        auto&& pFormat = find(VK_FORMAT_B8G8R8A8_UNORM);
        if (pFormat == surfaceFormats.end()) {
            /// breaks undocked viewports of ImGui
            pFormat = find(VK_FORMAT_A2B10G10R10_UNORM_PACK32);
        }
        if (pFormat == surfaceFormats.end()) {
            pFormat = surfaceFormats.begin();
        }

        /// the only undefined format means that the surface has no preferences
        m_colorFormat = pFormat->format == VK_FORMAT_UNDEFINED ? VK_FORMAT_B8G8R8A8_UNORM : pFormat->format;
        m_colorSpace = pFormat->colorSpace;

        VK_LOG("Swapchain::InitFormats() : color format: {}\n\tcolor space: {}",
            Tools::Convert::format_to_string(m_colorFormat), Tools::Convert::color_space_to_string(m_colorSpace));

        return true;
    }

    void Swapchain::DestroyBuffers() {
        EVK_TRACY_ZONE;

        for (auto&& buffer : m_buffers) {
            if (buffer.m_view != VK_NULL_HANDLE) {
                vkDestroyImageView(*m_device, buffer.m_view, nullptr);
            }
        }
        m_buffers.clear();
    }

    bool Swapchain::CreateBuffers() {
        EVK_TRACY_ZONE;

        uint32_t imagesCount = 0;
        if (vkGetSwapchainImagesKHR(*m_device, m_swapchain, &imagesCount, nullptr) != VK_SUCCESS || imagesCount == 0) {
            VK_ERROR("Swapchain::CreateBuffers() : failed to get swapchain images count!");
            return false;
        }

        SR_UTILS_NS::Vector<VkImage> images(imagesCount);
        const VkResult imagesResult = vkGetSwapchainImagesKHR(*m_device, m_swapchain, &imagesCount, images.data());
        if (imagesResult != VK_SUCCESS) {
            VK_ERROR("Swapchain::CreateBuffers() : failed to get swapchain images! Reason: {}", Tools::Convert::result_to_description(imagesResult));
            return false;
        }

        VkImageViewCreateInfo viewCreateInfo = Tools::Initializers::ImageViewCreateInfo();
        viewCreateInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        viewCreateInfo.format = m_colorFormat;
        viewCreateInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        viewCreateInfo.subresourceRange.levelCount = 1;
        viewCreateInfo.subresourceRange.layerCount = 1;

        m_buffers.reserve(images.size());
        for (auto&& image : images) {
            viewCreateInfo.image = image;

            SwapChainBuffer buffer;
            buffer.m_image = image;
            const VkResult result = vkCreateImageView(*m_device, &viewCreateInfo, nullptr, &buffer.m_view);
            if (result != VK_SUCCESS) {
                VK_ERROR("Swapchain::CreateBuffers() : failed to create image view! Reason: {}", Tools::Convert::result_to_description(result));
                return false;
            }
            m_buffers.emplace_back(buffer);
        }

        return true;
    }

    VkResult Swapchain::AcquireNextImage(VkSemaphore presentCompleteSemaphore, uint32_t* pImageIndex) const {
        EVK_TRACY_ZONE;

    #ifdef EVK_ANDROID
        constexpr uint64_t timeout = 100000000ull;
    #else
        constexpr uint64_t timeout = UINT64_MAX;
    #endif

        return vkAcquireNextImageKHR(*m_device, m_swapchain, timeout, presentCompleteSemaphore, VK_NULL_HANDLE, pImageIndex);
    }

    bool Swapchain::SurfaceIsAvailable() const {
        VkSurfaceCapabilitiesKHR surfaceCapabilities = {};
        if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(*m_device, *m_surface, &surfaceCapabilities) != VK_SUCCESS) {
            return false;
        }

        return surfaceCapabilities.currentExtent.width != 0 && surfaceCapabilities.currentExtent.height != 0;
    }

    VkResult Swapchain::QueuePresent(VkQueue queue, uint32_t imageIndex, VkSemaphore waitSemaphore) const {
        EVK_TRACY_ZONE;

        VkPresentInfoKHR presentInfo = {};
        presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
        presentInfo.swapchainCount = 1;
        presentInfo.pSwapchains = &m_swapchain;
        presentInfo.pImageIndices = &imageIndex;

        if (waitSemaphore != VK_NULL_HANDLE) {
            presentInfo.pWaitSemaphores = &waitSemaphore;
            presentInfo.waitSemaphoreCount = 1;
        }

        return vkQueuePresentKHR(queue, &presentInfo);
    }

    void Swapchain::SetVSync(bool vsync) {
        if (m_vsync == vsync) {
            return;
        }

        m_vsync = vsync;
        m_presentMode = VK_PRESENT_MODE_MAX_ENUM_KHR;
        m_dirty = true;
    }
}
