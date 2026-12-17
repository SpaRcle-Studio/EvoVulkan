//
// Created by Monika on 09.02.2022.
//

#ifndef EVOVULKAN_VMABUFFER_H
#define EVOVULKAN_VMABUFFER_H

#include <EvoVulkan/Memory/Allocator.h>

namespace EvoVulkan::Types {
    struct VmaBufferDebugInfo {
        uint32_t itemSize = 0;
        uint32_t itemCount = 0;
    };

    class DLL_EVK_EXPORT VmaBuffer : public Tools::NonCopyable {
    private:
        explicit VmaBuffer(Memory::Allocator* pAllocator);

    public:
        ~VmaBuffer() override;

        operator VkBuffer() const { return m_buffer.m_buffer; }

    public:
        /// nullptr if the memory is not allocated
        static VmaBuffer* Create(
            Memory::Allocator* pAllocator,
            VkBufferUsageFlags bufferUsage,
            VmaMemoryUsage memoryUsage,
            VkDeviceSize size,
            const void* pData = nullptr
        );

        static VmaBuffer* Create(
            Memory::Allocator* pAllocator,
            VkBufferUsageFlags bufferUsage,
            VmaMemoryUsage memoryUsage,
            VkDeviceSize size,
            VkSharingMode sharingMode,
            VkBufferCreateFlags createFlags,
            VmaAllocationCreateFlags allocateFlags,
            const void* pData = nullptr
        );

        /// Staging buffer
        static VmaBuffer* Create(Memory::Allocator* pAllocator, VkDeviceSize size, const void* pData = nullptr);

    public:
        EVK_NODISCARD const VmaBufferDebugInfo& GetDebugInfo() const { return m_debugInfo; }
        EVK_NODISCARD const VkBuffer* GetCRef() const { return &m_buffer.m_buffer; }
        EVK_NODISCARD VkDescriptorBufferInfo* GetDescriptorRef() { return &m_descriptor; }
        EVK_NODISCARD VkDeviceSize GetSize() const noexcept { return m_bufferCreateInfo.size; }
        EVK_NODISCARD VkBufferUsageFlags GetUsage() const noexcept { return m_bufferCreateInfo.usage; }
        EVK_NODISCARD VmaMemoryUsage GetMemoryUsage() const noexcept { return m_memoryUsage; }

        void SetDebugInfo(const VmaBufferDebugInfo& debugInfo) { m_debugInfo = debugInfo; }

        /// The buffer only grows, its content is lost
        bool Reserve(VkDeviceSize newSize);

        /// Zero size - the whole buffer
        bool CopyToDevice(const void* pData, uint64_t size = 0, bool flush = false);
        bool CopyFromDevice(void* pData, uint64_t size = 0);

        VkResult Flush(uint64_t offset, uint64_t size);
        VkResult Map();
        void* MapData();
        void Unmap();

    private:
        bool Allocate();

    private:
        VkBufferCreateInfo m_bufferCreateInfo = { };
        VmaMemoryUsage m_memoryUsage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
        VmaAllocationCreateFlags m_allocateFlags = 0;

        bool m_persistentMapped = false;
        void* m_mapped = nullptr;

        Memory::Allocator* m_allocator = nullptr;
        Memory::Buffer m_buffer;
        VkDescriptorBufferInfo m_descriptor = { };
        VmaBufferDebugInfo m_debugInfo;

    };
}

#endif //EVOVULKAN_VMABUFFER_H
