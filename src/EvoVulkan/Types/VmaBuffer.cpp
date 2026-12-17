//
// Created by Monika on 09.02.2022.
//

#include <EvoVulkan/Types/VmaBuffer.h>
#include <EvoVulkan/Tools/VulkanConverter.h>
#include <EvoVulkan/Tools/VulkanInitializers.h>

namespace EvoVulkan::Types {
    VmaBuffer::VmaBuffer(Memory::Allocator* pAllocator)
        : m_allocator(pAllocator)
    { }

    VmaBuffer::~VmaBuffer() {
        Unmap();
        m_allocator->FreeBuffer(m_buffer);
    }

    VmaBuffer* VmaBuffer::Create(
        Memory::Allocator* pAllocator,
        VkBufferUsageFlags bufferUsage,
        VmaMemoryUsage memoryUsage,
        VkDeviceSize size,
        const void* pData
    ) {
        return Create(pAllocator, bufferUsage, memoryUsage, size, VK_SHARING_MODE_EXCLUSIVE, 0, 0, pData);
    }

    VmaBuffer* VmaBuffer::Create(Memory::Allocator* pAllocator, VkDeviceSize size, const void* pData) {
        return Create(pAllocator, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VMA_MEMORY_USAGE_CPU_ONLY, size, pData);
    }

    VmaBuffer* VmaBuffer::Create(
        Memory::Allocator* pAllocator,
        VkBufferUsageFlags bufferUsage,
        VmaMemoryUsage memoryUsage,
        VkDeviceSize size,
        VkSharingMode sharingMode,
        VkBufferCreateFlags createFlags,
        VmaAllocationCreateFlags allocateFlags,
        const void* pData
    ) {
        EVK_TRACY_ZONE;

        auto&& pBuffer = new VmaBuffer(pAllocator);
        pBuffer->m_bufferCreateInfo = Tools::Initializers::BufferCreateInfo(bufferUsage, size);
        pBuffer->m_bufferCreateInfo.sharingMode = sharingMode;
        pBuffer->m_bufferCreateInfo.flags = createFlags;
        pBuffer->m_memoryUsage = memoryUsage;
        pBuffer->m_allocateFlags = allocateFlags;

        if (!pBuffer->Allocate() || (pData && !pBuffer->CopyToDevice(pData, 0, true))) {
            VK_ERROR("VmaBuffer::Create() : failed to create buffer! Size: {}", size);
            delete pBuffer;
            return nullptr;
        }

        return pBuffer;
    }

    bool VmaBuffer::Allocate() {
        m_buffer = m_allocator->AllocBuffer(m_bufferCreateInfo, m_memoryUsage, m_allocateFlags);
        if (m_buffer.m_allocation == VK_NULL_HANDLE) {
            return false;
        }

        if (m_allocateFlags & VMA_ALLOCATION_CREATE_MAPPED_BIT) {
            VmaAllocationInfo allocationInfo = {};
            vmaGetAllocationInfo(*m_allocator, m_buffer.m_allocation, &allocationInfo);
            m_mapped = allocationInfo.pMappedData;
            m_persistentMapped = m_mapped != nullptr;
        }

        m_descriptor.offset = 0;
        m_descriptor.buffer = m_buffer.m_buffer;
        m_descriptor.range = m_bufferCreateInfo.size;

        return true;
    }

    bool VmaBuffer::Reserve(VkDeviceSize newSize) {
        EVK_TRACY_ZONE;

        if (newSize <= GetSize()) {
            return m_buffer.m_allocation != VK_NULL_HANDLE;
        }

        Unmap();
        m_allocator->FreeBuffer(m_buffer);
        m_mapped = nullptr;
        m_persistentMapped = false;

        m_bufferCreateInfo.size = newSize;
        if (!Allocate()) {
            VK_ERROR("VmaBuffer::Reserve() : failed to allocate memory! Size: {}", newSize);
            m_bufferCreateInfo.size = 0;
            return false;
        }

        return true;
    }

    bool VmaBuffer::CopyToDevice(const void* pData, uint64_t size, bool flush) {
        EVK_TRACY_ZONE;

        if (size > GetSize()) {
            VK_HALT("VmaBuffer::CopyToDevice() : size is greater than buffer size!");
            return false;
        }

        void* pMapped = MapData();
        if (!pMapped) {
            return false;
        }

        const uint64_t copySize = size == 0 ? GetSize() : size;
        memcpy(pMapped, pData, copySize);

        if (flush) {
            Flush(0, copySize);
        }

        Unmap();
        return true;
    }

    bool VmaBuffer::CopyFromDevice(void* pData, uint64_t size) {
        EVK_TRACY_ZONE;

        if (size > GetSize()) {
            VK_ERROR("VmaBuffer::CopyFromDevice() : size is greater than buffer size!");
            return false;
        }

        const void* pMapped = MapData();
        if (!pMapped) {
            return false;
        }

        const uint64_t copySize = size == 0 ? GetSize() : size;
        /// does nothing for coherent memory
        vmaInvalidateAllocation(*m_allocator, m_buffer.m_allocation, 0, copySize);
        memcpy(pData, pMapped, copySize);

        Unmap();
        return true;
    }

    VkResult VmaBuffer::Map() {
        if (m_buffer.m_allocation == VK_NULL_HANDLE) {
            return VK_INCOMPLETE;
        }

        if (m_persistentMapped) {
            return VK_SUCCESS;
        }

        EVK_TRACY_ZONE;

        if (m_mapped) {
            VK_HALT("VmaBuffer::Map() : memory is already mapped!");
            return VK_ERROR_MEMORY_MAP_FAILED;
        }

        return vmaMapMemory(*m_allocator, m_buffer.m_allocation, &m_mapped);
    }

    void* VmaBuffer::MapData() {
        const VkResult result = Map();
        if (result != VK_SUCCESS) {
            VK_ERROR("VmaBuffer::MapData() : failed to map memory!\n\tReason: {}\n\tDescription: {}",
                Tools::Convert::result_to_string(result), Tools::Convert::result_to_description(result));
            return nullptr;
        }
        return m_mapped;
    }

    void VmaBuffer::Unmap() {
        if (m_persistentMapped || !m_mapped) {
            return;
        }

        EVK_TRACY_ZONE;
        vmaUnmapMemory(*m_allocator, m_buffer.m_allocation);
        m_mapped = nullptr;
    }

    VkResult VmaBuffer::Flush(uint64_t offset, uint64_t size) {
        if (!m_mapped) SR_UNLIKELY_ATTRIBUTE {
            VK_ERROR("VmaBuffer::Flush() : memory is not mapped!");
            return VK_INCOMPLETE;
        }

        if (size + offset > GetSize()) SR_UNLIKELY_ATTRIBUTE {
            VK_ERROR("VmaBuffer::Flush() : size is greater than buffer size!");
            return VK_INCOMPLETE;
        }

        return vmaFlushAllocation(*m_allocator, m_buffer.m_allocation, offset, size);
    }
}
