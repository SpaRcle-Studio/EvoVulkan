//
// Created by Monika on 01.02.2022.
//

#include <EvoVulkan/Memory/Allocator.h>
#include <EvoVulkan/Types/Device.h>
#include <EvoVulkan/Types/Image.h>

namespace EvoVulkan::Memory {
    Allocator::~Allocator() {
        if (m_vmaAllocator) {
            vmaDestroyAllocator(m_vmaAllocator);
            m_vmaAllocator = VK_NULL_HANDLE;
        }
    }

    Allocator* Allocator::Create(Types::Device* pDevice) {
        auto&& pAllocator = new Allocator(pDevice);

        if (!pAllocator->Init()) {
            VK_ERROR("Allocator::Create() : failed to initialize allocator!");
            delete pAllocator;
            return nullptr;
        }

        return pAllocator;
    }

    bool Allocator::Init() {
        VmaAllocatorCreateInfo createInfo = {};
        /// VMA does not lock its mutexes: the allocator must be used from one thread
        createInfo.flags = VMA_ALLOCATOR_CREATE_EXTERNALLY_SYNCHRONIZED_BIT;
        createInfo.physicalDevice = *m_device;
        createInfo.device = *m_device;
        createInfo.preferredLargeHeapBlockSize = 256 * 1024 * 1024;
        createInfo.instance = *m_device->GetInstance();
        /// VMA собран для Vulkan 1.2 (VMA_VULKAN_VERSION в VmaUsage.h) и отвергает версию выше
        createInfo.vulkanApiVersion = EVK_MIN(m_device->GetInstance()->GetVersion(), static_cast<uint32_t>(VK_API_VERSION_1_2));

        const VkResult result = vmaCreateAllocator(&createInfo, &m_vmaAllocator);
        if (result != VK_SUCCESS) {
            VK_ERROR("Allocator::Init() : failed to create vma allocator!\n\tReason: {}\n\tDescription: {}",
                Tools::Convert::result_to_string(result), Tools::Convert::result_to_description(result));
            return false;
        }

        return true;
    }

    Types::Image Allocator::AllocImage(const VkImageCreateInfo& info, bool cpuUsage) {
        EVK_TRACY_ZONE;

        VmaAllocationCreateInfo allocationCreateInfo = {};
        allocationCreateInfo.usage = cpuUsage ? VMA_MEMORY_USAGE_CPU_ONLY : VMA_MEMORY_USAGE_GPU_ONLY;

        Types::Image image;
        VmaAllocationInfo allocationInfo = {};
        const VkResult result = vmaCreateImage(m_vmaAllocator, &info, &allocationCreateInfo, &image.m_image, &image.m_allocation, &allocationInfo);
        if (result != VK_SUCCESS) {
            VK_ERROR("Allocator::AllocImage() : failed to create image!\n\tReason: {}\n\tDescription: {}",
                Tools::Convert::result_to_string(result), Tools::Convert::result_to_description(result));
            return Types::Image();
        }

        image.m_allocator = m_vmaAllocator;
        OnMemoryAllocated(allocationInfo.size);

        return image;
    }

    void Allocator::FreeImage(Types::Image& image) {
        if (image.m_allocator != m_vmaAllocator) {
            VK_ERROR("Allocator::FreeImage() : allocators are different!");
            return;
        }

        OnMemoryFreed(GetAllocationSize(image.m_allocation));
        vmaDestroyImage(m_vmaAllocator, image.m_image, image.m_allocation);

        image.m_image = VK_NULL_HANDLE;
        image.m_allocation = VK_NULL_HANDLE;
        image.m_allocator = VK_NULL_HANDLE;
    }

    Buffer Allocator::AllocBuffer(const VkBufferCreateInfo& info, VmaMemoryUsage usage, VmaAllocationCreateFlags flags) {
        EVK_TRACY_ZONE;

        VmaAllocationCreateInfo allocationCreateInfo = {};
        allocationCreateInfo.flags = flags;
        allocationCreateInfo.usage = usage;

        Buffer buffer;
        VmaAllocationInfo allocationInfo = {};
        const VkResult result = vmaCreateBuffer(m_vmaAllocator, &info, &allocationCreateInfo, &buffer.m_buffer, &buffer.m_allocation, &allocationInfo);
        if (result != VK_SUCCESS) {
            VK_ERROR("Allocator::AllocBuffer() : failed to create buffer!\n\tReason: {}\n\tDescription: {}",
                Tools::Convert::result_to_string(result), Tools::Convert::result_to_description(result));
            return Buffer();
        }

        OnMemoryAllocated(allocationInfo.size);

        return buffer;
    }

    void Allocator::FreeBuffer(Buffer& buffer) {
        if (buffer.m_allocation == VK_NULL_HANDLE) {
            return;
        }

        OnMemoryFreed(GetAllocationSize(buffer.m_allocation));
        vmaDestroyBuffer(m_vmaAllocator, buffer.m_buffer, buffer.m_allocation);

        buffer = Buffer();
    }

    uint64_t Allocator::GetAllocationSize(VmaAllocation allocation) const {
        VmaAllocationInfo allocationInfo = {};
        vmaGetAllocationInfo(m_vmaAllocator, allocation, &allocationInfo);
        return allocationInfo.size;
    }

    void Allocator::OnMemoryAllocated(uint64_t size) {
        ++m_allocationsCount;
        SetAllocatedSize(m_allocatedSize + size);
    }

    void Allocator::OnMemoryFreed(uint64_t size) {
        if (m_allocationsCount == 0 || size > m_allocatedSize) {
            VK_WARN("Allocator::OnMemoryFreed() : more memory is freed than was allocated!");
            m_allocationsCount = 0;
            SetAllocatedSize(0);
            return;
        }

        --m_allocationsCount;
        SetAllocatedSize(m_allocatedSize - size);
    }

    void Allocator::SetAllocatedSize(uint64_t size) {
        m_allocatedSize = size;
        Tools::SetLoggedVideoMemory(size);
        EVK_TRACY_PLOT_CONFIG_MEMORY("VRAM Usage");
        EVK_TRACY_PLOT("VRAM Usage", static_cast<int64_t>(size));
    }
}
