//
// Created by Monika on 17.12.2026.
//

#include <EvoVulkan/Tools/VulkanHelper.h>

namespace EvoVulkan::Tools {
    namespace Details {
        static bool ContainsAny(const char* pMessage, std::initializer_list<const char*> patterns) {
            for (auto&& pPattern : patterns) {
                if (strstr(pMessage, pPattern)) {
                    return true;
                }
            }
            return false;
        }

        static VKAPI_ATTR VkBool32 VKAPI_CALL DebugReportCallback(
            VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
            VkDebugUtilsMessageTypeFlagsEXT,
            const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
            void*
        ) {
            EVK_TRACY_ZONE;

            const char* pMessage = pCallbackData->pMessage;
            auto&& settings = GetValidationSettings();

            switch (messageSeverity) {
                case VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT:
                    VK_LOG("DebugReportCallback(SEVERITY_VERBOSE) : {}", pMessage);
                    break;
                case VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT:
                    VK_INFO("DebugReportCallback(SEVERITY_INFO) : {}", pMessage);
                    break;
                case VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT: {
                    const bool isMuted = ContainsAny(pMessage, {
                        "BestPractices-vkCreateCommandPool-command-buffer-reset",
                        "BestPractices-vkCreateInstance-specialuse-extension-debugging",
                        "vkGetPhysicalDeviceSurfaceCapabilitiesKHR():  Returned error VK_ERROR_UNKNOWN"
                    });
                    const bool isSmallAllocation = settings.muteSmallMemoryAllocations && ContainsAny(pMessage, {
                        "BestPractices-vkAllocateMemory-small-allocation",
                        "BestPractices-vkBindMemory-small-dedicated-allocation"
                    });

                    if (isMuted || isSmallAllocation) {
                        VK_LOG("DebugReportCallback(SEVERITY_WARNING) : [MUTED] {}", pMessage);
                    }
                    else {
                        VK_WARN("DebugReportCallback(SEVERITY_WARNING) : {}", pMessage);
                    }
                    break;
                }
                case VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT:
                    if (ContainsAny(pMessage, { "loader_get_json: Failed to open JSON" })) {
                        VK_LOG("DebugReportCallback(SEVERITY_ERROR) : [MUTED] {}", pMessage);
                    }
                    else if (settings.errorAsAssert) {
                        VK_HALT("DebugReportCallback(SEVERITY_ERROR) : {}\nA validation error caused execution to stop because \"ValidationErrorAsAssert\" is set to \"true\".", pMessage);
                    }
                    else {
                        VK_ERROR("DebugReportCallback(SEVERITY_ERROR) : {}", pMessage);
                    }
                    break;
                default:
                    VK_HALT("DebugReportCallback() : unhandled message: {}", pMessage);
                    break;
            }

            /// VK_TRUE aborts the call that caused the message
            return VK_FALSE;
        }
    }

    bool IsFormatInRange(VkFormat format) {
        return format >= VK_FORMAT_UNDEFINED && format <= VK_FORMAT_A4B4G4R4_UNORM_PACK16_EXT;
    }

    void PopulateDebugMessengerCreateInfo(VkDebugUtilsMessengerCreateInfoEXT& createInfo) {
        createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
        createInfo.messageSeverity =
            VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT |
            VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT |
            VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
            VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
        createInfo.messageType =
            VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
            VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
            VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
        createInfo.pfnUserCallback = Details::DebugReportCallback;
    }

    void DestroyDebugUtilsMessengerEXT(VkInstance instance, VkDebugUtilsMessengerEXT debugMessenger, const VkAllocationCallbacks* pAllocator) {
        const auto pDestroyFunction = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(vkGetInstanceProcAddr(instance, "vkDestroyDebugUtilsMessengerEXT"));
        if (pDestroyFunction) {
            pDestroyFunction(instance, debugMessenger, pAllocator);
        }
    }

    VkPresentModeKHR GetPresentMode(VkPhysicalDevice physicalDevice, VkSurfaceKHR surface, bool vsync) {
        EVK_TRACY_ZONE;

        uint32_t presentModesCount = 0;
        if (vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, surface, &presentModesCount, nullptr) != VK_SUCCESS) {
            VK_ERROR("Tools::GetPresentMode() : failed to get physical device surface present modes! (count)");
            return VK_PRESENT_MODE_MAX_ENUM_KHR;
        }

        SR_UTILS_NS::Vector<VkPresentModeKHR> presentModes(presentModesCount);
        if (vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, surface, &presentModesCount, presentModes.data()) != VK_SUCCESS) {
            VK_ERROR("Tools::GetPresentMode() : failed to get physical device surface present modes! (data)");
            return VK_PRESENT_MODE_MAX_ENUM_KHR;
        }

        SR_UTILS_NS::String presentModesLog;
        for (auto&& presentMode : presentModes) {
            presentModesLog += presentModesLog.empty() ? "" : ", ";
            presentModesLog += Convert::PresentModeToString(presentMode);
        }
        VK_LOG("Tools::GetPresentMode() : available present modes: {}", presentModesLog);

        /// MAILBOX does not limit the frame rate, FIFO_RELAXED presents a late frame without waiting for the vertical blank
        if (vsync) {
            return VK_PRESENT_MODE_FIFO_KHR;
        }

        static constexpr std::array priority = {
            VK_PRESENT_MODE_IMMEDIATE_KHR,
            VK_PRESENT_MODE_MAILBOX_KHR,
            VK_PRESENT_MODE_FIFO_RELAXED_KHR
        };

        for (auto&& presentMode : priority) {
            if (presentModes.find(presentMode) != presentModes.end()) {
                return presentMode;
            }
        }

        /// the only mode that is always supported
        return VK_PRESENT_MODE_FIFO_KHR;
    }

    VkSampleCountFlagBits GetMaxUsableSampleCount(VkPhysicalDevice physicalDevice) {
        const VkPhysicalDeviceLimits limits = GetDeviceProperties(physicalDevice).limits;
        const VkSampleCountFlags counts = limits.framebufferColorSampleCounts & limits.framebufferDepthSampleCounts;

        for (const auto sampleCount : {
            VK_SAMPLE_COUNT_64_BIT, VK_SAMPLE_COUNT_32_BIT, VK_SAMPLE_COUNT_16_BIT,
            VK_SAMPLE_COUNT_8_BIT, VK_SAMPLE_COUNT_4_BIT, VK_SAMPLE_COUNT_2_BIT
        }) {
            if (counts & sampleCount) {
                return sampleCount;
            }
        }

        return VK_SAMPLE_COUNT_1_BIT;
    }

    VkPhysicalDeviceProperties GetDeviceProperties(VkPhysicalDevice physicalDevice) {
        VkPhysicalDeviceProperties properties = {};
        vkGetPhysicalDeviceProperties(physicalDevice, &properties);
        return properties;
    }

    SR_UTILS_NS::Vector<VkPhysicalDevice> GetAllDevices(VkInstance instance) {
        uint32_t devicesCount = 0;
        vkEnumeratePhysicalDevices(instance, &devicesCount, nullptr);

        if (devicesCount == 0) {
            VK_ERROR("Tools::GetAllDevices() : failed to find GPUs with Vulkan support!");
            return { };
        }

        SR_UTILS_NS::Vector<VkPhysicalDevice> devices(devicesCount);
        vkEnumeratePhysicalDevices(instance, &devicesCount, devices.data());

        return devices;
    }

    SR_UTILS_NS::Vector<VkExtensionProperties> GetSupportedInstanceExtensions() {
        EVK_TRACY_ZONE;

        uint32_t extensionsCount = 0;
        vkEnumerateInstanceExtensionProperties(nullptr, &extensionsCount, nullptr);
        SR_UTILS_NS::Vector<VkExtensionProperties> extensions(extensionsCount);
        vkEnumerateInstanceExtensionProperties(nullptr, &extensionsCount, extensions.data());

        return extensions;
    }

    SR_UTILS_NS::Vector<VkExtensionProperties> GetSupportedDeviceExtensions(VkPhysicalDevice device) {
        EVK_TRACY_ZONE;

        uint32_t extensionsCount = 0;
        vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionsCount, nullptr);
        SR_UTILS_NS::Vector<VkExtensionProperties> extensions(extensionsCount);
        vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionsCount, extensions.data());

        return extensions;
    }

    bool IsExtensionSupported(const SR_UTILS_NS::Vector<VkExtensionProperties>& supportedExtensions, const char* pExtension) {
        for (auto&& supportedExtension : supportedExtensions) {
            if (strcmp(supportedExtension.extensionName, pExtension) == 0) {
                return true;
            }
        }
        return false;
    }
}
