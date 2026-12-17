//
// Created by Monika on 01.02.2022.
//

#ifndef EVOVULKAN_DEVICETOOLS_H
#define EVOVULKAN_DEVICETOOLS_H

#include <EvoVulkan/macros.h>

namespace EvoVulkan::Tools {
    struct DeviceSelectionInfo {
        VkPhysicalDeviceType type = VK_PHYSICAL_DEVICE_TYPE_MAX_ENUM;
        SR_UTILS_NS::String name;
        bool llvmPipe = false;
        uint32_t extensions = 0;
        uint64_t heapsSize = 0;
        VkPhysicalDevice device = VK_NULL_HANDLE;
    };

    SR_UTILS_NS::String GetDeviceName(VkPhysicalDevice physicalDevice);

    /// surface may be VK_NULL_HANDLE
    bool IsDeviceSuitable(VkPhysicalDevice physicalDevice, VkSurfaceKHR surface, const SR_UTILS_NS::Vector<const char*>& extensions);

    DeviceSelectionInfo GetSelectionDeviceInfo(VkPhysicalDevice device);

    VkPhysicalDevice SelectBetterDevice(const SR_UTILS_NS::Vector<DeviceSelectionInfo>& devices);
}

#endif //EVOVULKAN_DEVICETOOLS_H
