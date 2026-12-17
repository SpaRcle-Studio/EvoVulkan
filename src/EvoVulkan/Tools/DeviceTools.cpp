//
// Created by Monika on 01.02.2022.
//

#include <EvoVulkan/Tools/DeviceTools.h>
#include <EvoVulkan/Tools/VulkanHelper.h>

namespace EvoVulkan::Tools {
    namespace Details {
        /// Less is better
        static uint32_t GetDeviceTypeRank(const DeviceSelectionInfo& device) {
            if (device.llvmPipe) {
                return 4;
            }

            switch (device.type) {
                case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU: return 0;
                case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU: return 1;
                case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU: return 2;
                case VK_PHYSICAL_DEVICE_TYPE_CPU: return 3;
                default: return 5;
            }
        }

        static bool IsBetterDevice(const DeviceSelectionInfo& left, const DeviceSelectionInfo& right) {
            const uint32_t leftRank = GetDeviceTypeRank(left);
            const uint32_t rightRank = GetDeviceTypeRank(right);
            if (leftRank != rightRank) {
                return leftRank < rightRank;
            }

            if (left.extensions != right.extensions) {
                return left.extensions > right.extensions;
            }

            return left.heapsSize > right.heapsSize;
        }
    }

    SR_UTILS_NS::String GetDeviceName(VkPhysicalDevice physicalDevice) {
        if (!physicalDevice) {
            return "Error: Device is nullptr!";
        }
        return GetDeviceProperties(physicalDevice).deviceName;
    }

    bool IsDeviceSuitable(VkPhysicalDevice physicalDevice, VkSurfaceKHR surface, const SR_UTILS_NS::Vector<const char*>& extensions) {
        const auto supportedExtensions = GetSupportedDeviceExtensions(physicalDevice);
        for (auto&& pExtension : extensions) {
            if (!IsExtensionSupported(supportedExtensions, pExtension)) {
                VK_WARN("Tools::IsDeviceSuitable() : device \"{}\" doesn't support extension {}!", GetDeviceName(physicalDevice), pExtension);
            }
        }

        if (surface) {
            uint32_t formatsCount = 0;
            uint32_t presentModesCount = 0;
            const bool isQueried =
                vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &formatsCount, nullptr) == VK_SUCCESS &&
                vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, surface, &presentModesCount, nullptr) == VK_SUCCESS;

            if (!isQueried || formatsCount == 0 || presentModesCount == 0) {
                VK_WARN("Tools::IsDeviceSuitable() : device \"{}\" doesn't support swapchain!", GetDeviceName(physicalDevice));
                return false;
            }
        }

        VkPhysicalDeviceFeatures supportedFeatures = {};
        vkGetPhysicalDeviceFeatures(physicalDevice, &supportedFeatures);

        if (!supportedFeatures.samplerAnisotropy) {
            VK_WARN("Tools::IsDeviceSuitable() : device \"{}\" doesn't support anisotropy!", GetDeviceName(physicalDevice));
            return false;
        }

        return true;
    }

    DeviceSelectionInfo GetSelectionDeviceInfo(VkPhysicalDevice device) {
        DeviceSelectionInfo info;
        info.name = GetDeviceName(device);
        info.device = device;
        info.type = GetDeviceProperties(device).deviceType;
        info.extensions = static_cast<uint32_t>(GetSupportedDeviceExtensions(device).size());

        SR_UTILS_NS::String lowerName = info.name;
        lowerName.ToLowerInPlace();
        info.llvmPipe = lowerName.contains("llvmpipe");

        VkPhysicalDeviceMemoryProperties memoryProperties = {};
        vkGetPhysicalDeviceMemoryProperties(device, &memoryProperties);

        for (uint32_t i = 0; i < memoryProperties.memoryHeapCount; ++i) {
            if (memoryProperties.memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) {
                info.heapsSize += memoryProperties.memoryHeaps[i].size;
            }
        }

        return info;
    }

    VkPhysicalDevice SelectBetterDevice(const SR_UTILS_NS::Vector<DeviceSelectionInfo>& devices) {
        const DeviceSelectionInfo* pBestDevice = nullptr;

        for (auto&& device : devices) {
            VK_LOG("Tools::SelectBetterDevice() : name = \"{}\", type = {}, llvmpipe = {}, extensions = {}, heapsSize = {}",
                device.name, Convert::physical_device_type_to_string(device.type), device.llvmPipe, device.extensions, device.heapsSize);

            if (!pBestDevice || Details::IsBetterDevice(device, *pBestDevice)) {
                pBestDevice = &device;
            }
        }

        return pBestDevice ? pBestDevice->device : VK_NULL_HANDLE;
    }
}
