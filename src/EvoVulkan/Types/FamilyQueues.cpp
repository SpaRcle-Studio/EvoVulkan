//
// Created by Nikita on 12.04.2021.
//

#include <EvoVulkan/Types/FamilyQueues.h>
#include <EvoVulkan/Types/Surface.h>

#include <EvoVulkan/Tools/VulkanDebug.h>

namespace EvoVulkan::Types {
    namespace Details {
        /// Prefers a family without the excluded flags, otherwise returns the first family with the required flag
        static int32_t FindQueueFamily(const SR_UTILS_NS::Vector<VkQueueFamilyProperties>& families, VkQueueFlags requiredFlag, VkQueueFlags excludedFlags) {
            int32_t result = SR_ID_INVALID;
            for (uint32_t i = 0; i < families.size(); ++i) {
                if (!(families[i].queueFlags & requiredFlag)) {
                    continue;
                }
                if (!(families[i].queueFlags & excludedFlags)) {
                    return static_cast<int32_t>(i);
                }
                if (result == SR_ID_INVALID) {
                    result = static_cast<int32_t>(i);
                }
            }
            return result;
        }
    }

    FamilyQueues::FamilyQueues(VkPhysicalDevice physicalDevice, const Surface* pSurface)
        : m_physicalDevice(physicalDevice)
        , m_surface(pSurface)
    { }

    FamilyQueues::~FamilyQueues() {
        VK_LOG("FamilyQueues::Destroy() : destroy family queues...");
    }

    bool FamilyQueues::IsComplete() const {
        return (!m_surface || m_presentQueueFamilyIndex >= 0) &&
               m_graphicsQueueFamilyIndex >= 0 &&
               m_computeQueueFamilyIndex >= 0;
    }

    bool FamilyQueues::IsReady() const {
        return IsComplete() &&
               (!m_surface || m_presentQueue != VK_NULL_HANDLE) &&
               m_graphicsQueue != VK_NULL_HANDLE &&
               m_computeQueue != VK_NULL_HANDLE;
    }

    FamilyQueues* FamilyQueues::Find(VkPhysicalDevice physicalDevice, const Surface* pSurface) {
        auto&& pQueues = new FamilyQueues(physicalDevice, pSurface);

        if (!pQueues->FindIndices()) {
            delete pQueues;
            return nullptr;
        }

        return pQueues;
    }

    bool FamilyQueues::Initialize(VkDevice logicalDevice) {
        VK_GRAPH("FamilyQueues::Initialize() : initializing family queues...");

        if (!IsComplete()) {
            VK_ERROR("FamilyQueues::Initialize() : family queues aren't complete!");
            return false;
        }

        vkGetDeviceQueue(logicalDevice, m_graphicsQueueFamilyIndex, 0, &m_graphicsQueue);
        vkGetDeviceQueue(logicalDevice, m_computeQueueFamilyIndex, 0, &m_computeQueue);
        if (m_surface) {
            vkGetDeviceQueue(logicalDevice, m_presentQueueFamilyIndex, 0, &m_presentQueue);
        }

        if (!IsReady()) {
            VK_ERROR("FamilyQueues::Initialize() : failed to get device queues!");
            return false;
        }

        return true;
    }

    bool FamilyQueues::FindIndices() {
        uint32_t familiesCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(m_physicalDevice, &familiesCount, nullptr);
        SR_UTILS_NS::Vector<VkQueueFamilyProperties> families(familiesCount);
        vkGetPhysicalDeviceQueueFamilyProperties(m_physicalDevice, &familiesCount, families.data());

        for (uint32_t i = 0; i < families.size(); ++i) {
            const VkQueueFamilyProperties& family = families[i];
            VK_LOG("FamilyQueues::FindIndices() : queue family {}:\n\tCount: {}\n\tGraphics: {}\n\tCompute: {}\n\tTransfer: {}\n\tProtected: {}\n\tGranularity: {}x{}x{}",
                i,
                family.queueCount,
                (family.queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0,
                (family.queueFlags & VK_QUEUE_COMPUTE_BIT) != 0,
                (family.queueFlags & VK_QUEUE_TRANSFER_BIT) != 0,
                (family.queueFlags & VK_QUEUE_PROTECTED_BIT) != 0,
                family.minImageTransferGranularity.width,
                family.minImageTransferGranularity.height,
                family.minImageTransferGranularity.depth
            );
        }

        m_graphicsQueueFamilyIndex = Details::FindQueueFamily(families, VK_QUEUE_GRAPHICS_BIT, 0);
        m_computeQueueFamilyIndex = Details::FindQueueFamily(families, VK_QUEUE_COMPUTE_BIT, VK_QUEUE_GRAPHICS_BIT);
        m_transferQueueFamilyIndex = Details::FindQueueFamily(families, VK_QUEUE_TRANSFER_BIT, VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT);

        for (uint32_t i = 0; m_surface && i < families.size(); ++i) {
            VkBool32 isPresentSupported = VK_FALSE;
            vkGetPhysicalDeviceSurfaceSupportKHR(m_physicalDevice, i, *m_surface, &isPresentSupported);
            if (!isPresentSupported) {
                continue;
            }

            /// one family for both operations does not need shared swapchain images
            if (families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) {
                m_graphicsQueueFamilyIndex = static_cast<int32_t>(i);
                m_presentQueueFamilyIndex = static_cast<int32_t>(i);
                break;
            }

            if (m_presentQueueFamilyIndex == SR_ID_INVALID) {
                m_presentQueueFamilyIndex = static_cast<int32_t>(i);
            }
        }

        VK_LOG("FamilyQueues::FindIndices() : selected queue families: graphics = {}, compute = {}, transfer = {}, present = {}",
            m_graphicsQueueFamilyIndex, m_computeQueueFamilyIndex, m_transferQueueFamilyIndex, m_presentQueueFamilyIndex);

        return m_graphicsQueueFamilyIndex != SR_ID_INVALID;
    }
}
