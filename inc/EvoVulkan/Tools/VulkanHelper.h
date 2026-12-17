//
// Created by Nikita on 12.04.2021.
//

#ifndef EVOVULKAN_VULKANHELPER_H
#define EVOVULKAN_VULKANHELPER_H

#include <EvoVulkan/Tools/VulkanInitializers.h>
#include <EvoVulkan/Tools/VulkanConverter.h>
#include <EvoVulkan/Tools/VulkanDebug.h>
#include <EvoVulkan/Profile.h>

namespace EvoVulkan::Tools {
    bool IsFormatInRange(VkFormat format);

    void PopulateDebugMessengerCreateInfo(VkDebugUtilsMessengerCreateInfoEXT& createInfo);
    void DestroyDebugUtilsMessengerEXT(VkInstance instance, VkDebugUtilsMessengerEXT debugMessenger, const VkAllocationCallbacks* pAllocator);

    VkPresentModeKHR GetPresentMode(VkPhysicalDevice physicalDevice, VkSurfaceKHR surface, bool vsync);

    VkSampleCountFlagBits GetMaxUsableSampleCount(VkPhysicalDevice physicalDevice);
    VkPhysicalDeviceProperties GetDeviceProperties(VkPhysicalDevice physicalDevice);

    SR_UTILS_NS::Vector<VkPhysicalDevice> GetAllDevices(VkInstance instance);

    SR_UTILS_NS::Vector<VkExtensionProperties> GetSupportedInstanceExtensions();
    SR_UTILS_NS::Vector<VkExtensionProperties> GetSupportedDeviceExtensions(VkPhysicalDevice device);
    bool IsExtensionSupported(const SR_UTILS_NS::Vector<VkExtensionProperties>& supportedExtensions, const char* pExtension);
}

#endif //EVOVULKAN_VULKANHELPER_H
