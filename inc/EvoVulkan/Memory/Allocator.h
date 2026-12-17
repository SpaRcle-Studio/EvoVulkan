//
// Created by Monika on 01.02.2022.
//

#ifndef EVOVULKAN_ALLOCATOR_H
#define EVOVULKAN_ALLOCATOR_H

#include <EvoVulkan/Tools/VulkanDebug.h>
#include <EvoVulkan/Types/Base/VulkanObject.h>
#include <EvoVulkan/VmaUsage.h>

namespace EvoVulkan::Types {
    class Device;
    class Image;
}

namespace EvoVulkan::Memory {
    struct Buffer {
        VkBuffer m_buffer = VK_NULL_HANDLE;
        VmaAllocation m_allocation = VK_NULL_HANDLE;
    };

    class DLL_EVK_EXPORT Allocator : public Types::IVkObject {
    private:
        explicit Allocator(Types::Device* pDevice)
            : m_device(pDevice)
        { }

    public:
        ~Allocator() override;

        static Allocator* Create(Types::Device* pDevice);

        operator VmaAllocator() const { return m_vmaAllocator; }

    public:
        /// On failure handles of the result are null
        EVK_NODISCARD Buffer AllocBuffer(const VkBufferCreateInfo& info, VmaMemoryUsage usage, VmaAllocationCreateFlags flags);
        EVK_NODISCARD Types::Image AllocImage(const VkImageCreateInfo& info, bool cpuUsage);

        void FreeBuffer(Buffer& buffer);
        void FreeImage(Types::Image& image);

        EVK_NODISCARD Types::Device* GetDevice() const { return m_device; }
        EVK_NODISCARD uint64_t GetAllocatedMemorySize() const { return m_allocatedSize; }
        EVK_NODISCARD uint64_t GetAllocatedHeapsCount() const { return m_allocationsCount; }

    private:
        bool Init();

        EVK_NODISCARD uint64_t GetAllocationSize(VmaAllocation allocation) const;
        void OnMemoryAllocated(uint64_t size);
        void OnMemoryFreed(uint64_t size);
        void SetAllocatedSize(uint64_t size);

    private:
        Types::Device* m_device = nullptr;
        VmaAllocator m_vmaAllocator = VK_NULL_HANDLE;

        uint64_t m_allocatedSize = 0;
        uint32_t m_allocationsCount = 0;

    };
}

#endif //EVOVULKAN_ALLOCATOR_H
