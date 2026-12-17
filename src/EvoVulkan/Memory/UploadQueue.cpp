//
// Created by Monika on 17.12.2026.
//

#include <EvoVulkan/Memory/UploadQueue.h>
#include <EvoVulkan/Memory/Allocator.h>
#include <EvoVulkan/Tools/VulkanTools.h>
#include <EvoVulkan/Types/CmdPool.h>
#include <EvoVulkan/Types/Device.h>
#include <EvoVulkan/Types/VmaBuffer.h>

namespace EvoVulkan::Memory {
    namespace Details {
        static constexpr uint64_t UploadRingSize = 64ull * 1024ull * 1024ull;

        /// vkCmdCopyBufferToImage requires an offset which is a multiple of the texel size: 96 is a multiple of sizes of
        /// all formats with three and four components and of all compressed blocks
        static constexpr uint64_t UploadAlignment = 96;
    }

    UploadQueue::UploadQueue(Allocator* pAllocator)
        : m_allocator(pAllocator)
        , m_device(pAllocator->GetDevice())
    { }

    UploadQueue::~UploadQueue() {
        if (m_isBegun) {
            ReleaseCurrent();
        }

        WaitIdle();

        for (auto&& slot : m_free) {
            Tools::DestroyVulkanFence(*m_device, &slot.fence);
        }

        delete m_pRing;
        /// frees command buffers of slots
        delete m_cmdPool;
    }

    UploadQueue* UploadQueue::Create(Allocator* pAllocator) {
        auto&& pUploadQueue = new UploadQueue(pAllocator);
        if (!pUploadQueue->Init()) {
            VK_ERROR("UploadQueue::Create() : failed to initialize upload queue!");
            delete pUploadQueue;
            return nullptr;
        }
        return pUploadQueue;
    }

    bool UploadQueue::Init() {
        m_cmdPool = Types::CmdPool::Create(m_device, static_cast<uint32_t>(m_device->GetQueues()->GetGraphicsIndex()), true);
        if (!m_cmdPool) {
            return false;
        }

        m_pRing = Types::VmaBuffer::Create(
            m_allocator,
            VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
            VMA_MEMORY_USAGE_CPU_ONLY,
            Details::UploadRingSize,
            VK_SHARING_MODE_EXCLUSIVE,
            0,
            VMA_ALLOCATION_CREATE_MAPPED_BIT
        );

        return m_pRing != nullptr;
    }

    bool UploadQueue::Begin(uint64_t stagingSize, Upload& upload) {
        EVK_TRACY_ZONE;

        if (m_isBegun) {
            VK_HALT("UploadQueue::Begin() : the previous upload is not submitted!");
            return false;
        }

        while (!m_inFlight.empty() && vkGetFenceStatus(*m_device, m_inFlight.front().fence) == VK_SUCCESS) {
            ReleaseOldest();
        }

        if (!AllocateSlot()) {
            VK_ERROR("UploadQueue::Begin() : failed to allocate slot!");
            return false;
        }
        m_isBegun = true;

        if (!AllocateStaging(stagingSize)) {
            VK_ERROR("UploadQueue::Begin() : failed to allocate staging memory! Size: {}", stagingSize);
            ReleaseCurrent();
            return false;
        }

        VkCommandBufferBeginInfo beginInfo = Tools::Initializers::CommandBufferBeginInfo();
        beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

        if (const VkResult result = vkBeginCommandBuffer(m_current.commandBuffer, &beginInfo); result != VK_SUCCESS) {
            VK_ERROR("UploadQueue::Begin() : failed to begin command buffer! Reason: {}", Tools::Convert::result_to_description(result));
            ReleaseCurrent();
            return false;
        }

        upload = Upload();
        upload.commandBuffer = m_current.commandBuffer;

        if (stagingSize > 0) {
            auto&& pBuffer = m_current.pDedicatedBuffer ? m_current.pDedicatedBuffer : m_pRing;
            upload.stagingBuffer = *pBuffer;
            upload.stagingOffset = m_current.stagingOffset;
            upload.pStaging = static_cast<uint8_t*>(pBuffer->MapData()) + m_current.stagingOffset;
        }

        return true;
    }

    bool UploadQueue::Submit() {
        EVK_TRACY_ZONE;

        if (!m_isBegun) {
            VK_HALT("UploadQueue::Submit() : upload is not begun!");
            return false;
        }

        if (m_current.stagingSize > 0) {
            auto&& pBuffer = m_current.pDedicatedBuffer ? m_current.pDedicatedBuffer : m_pRing;
            pBuffer->Flush(m_current.stagingOffset, m_current.stagingSize);
        }

        /// barriers of an upload do not know which stages will use the image in the next submits
        VkMemoryBarrier barrier = {};
        barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
        barrier.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
        vkCmdPipelineBarrier(
            m_current.commandBuffer,
            VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
            VK_PIPELINE_STAGE_ALL_COMMANDS_BIT | VK_PIPELINE_STAGE_HOST_BIT,
            0, 1, &barrier, 0, nullptr, 0, nullptr
        );

        VkResult result = vkEndCommandBuffer(m_current.commandBuffer);
        if (result == VK_SUCCESS) {
            VkSubmitInfo submitInfo = Tools::Initializers::SubmitInfo();
            submitInfo.commandBufferCount = 1;
            submitInfo.pCommandBuffers = &m_current.commandBuffer;

            EVK_TRACY_ZONE_N("vkQueueSubmit");
            result = vkQueueSubmit(m_device->GetQueues()->GetGraphicsQueue(), 1, &submitInfo, m_current.fence);
        }

        if (result != VK_SUCCESS) {
            VK_ERROR("UploadQueue::Submit() : failed to submit upload! Reason: {}", Tools::Convert::result_to_description(result));
            if (result == VK_ERROR_DEVICE_LOST) {
                m_device->OnDeviceLost();
            }
            ReleaseCurrent();
            return false;
        }

        m_inFlight.emplace_back(m_current);
        m_current = Slot();
        m_isBegun = false;

        return true;
    }

    void UploadQueue::WaitIdle() {
        while (!m_inFlight.empty()) {
            WaitOldest();
        }
    }

    bool UploadQueue::AllocateSlot() {
        if (!m_free.empty()) {
            m_current = m_free.back();
            m_free.pop_back();
            return true;
        }

        m_current = Slot();
        m_current.fence = Tools::CreateVulkanFence(*m_device, 0);
        if (m_current.fence == VK_NULL_HANDLE) {
            return false;
        }

        m_current.commandBuffer = Tools::AllocateCommandBuffer(
            *m_device,
            Tools::Initializers::CommandBufferAllocateInfo(*m_cmdPool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1)
        );
        if (m_current.commandBuffer == VK_NULL_HANDLE) {
            Tools::DestroyVulkanFence(*m_device, &m_current.fence);
            return false;
        }

        return true;
    }

    bool UploadQueue::AllocateStaging(uint64_t size) {
        if (size == 0) {
            return true;
        }

        if (size > Details::UploadRingSize) {
            /// several huge buffers at the same time may exhaust the host memory
            while (HasDedicatedBuffers()) {
                WaitOldest();
            }

            m_current.pDedicatedBuffer = Types::VmaBuffer::Create(m_allocator, size);
            m_current.stagingSize = size;
            return m_current.pDedicatedBuffer != nullptr;
        }

        uint64_t offset = 0;
        while (!FindRingSpace(size, offset)) {
            WaitOldest();
        }

        m_current.stagingOffset = offset;
        m_current.stagingSize = size;

        const uint64_t alignedSize = (size + Details::UploadAlignment - 1) / Details::UploadAlignment * Details::UploadAlignment;
        m_ringHead = EVK_MIN(offset + alignedSize, Details::UploadRingSize);

        return true;
    }

    bool UploadQueue::FindRingSpace(uint64_t size, uint64_t& offset) const {
        auto&& pOldest = m_inFlight.find_if([](const Slot& slot) {
            return slot.stagingSize > 0 && !slot.pDedicatedBuffer;
        });

        if (pOldest == m_inFlight.end()) {
            offset = 0;
            return true;
        }

        const uint64_t tail = pOldest->stagingOffset;

        /// the equality means that the ring is full
        if (m_ringHead <= tail) {
            offset = m_ringHead;
            return tail - m_ringHead >= size;
        }

        if (Details::UploadRingSize - m_ringHead >= size) {
            offset = m_ringHead;
            return true;
        }

        offset = 0;
        return tail >= size;
    }

    bool UploadQueue::HasDedicatedBuffers() const {
        for (auto&& slot : m_inFlight) {
            if (slot.pDedicatedBuffer) {
                return true;
            }
        }
        return false;
    }

    void UploadQueue::WaitOldest() {
        EVK_TRACY_ZONE;
        m_device->WaitForFence(m_inFlight.front().fence);
        ReleaseOldest();
    }

    void UploadQueue::ReleaseOldest() {
        Slot slot = m_inFlight.front();
        m_inFlight.erase(m_inFlight.begin());

        vkResetFences(*m_device, 1, &slot.fence);
        delete slot.pDedicatedBuffer;

        slot.pDedicatedBuffer = nullptr;
        slot.stagingOffset = 0;
        slot.stagingSize = 0;
        m_free.emplace_back(slot);
    }

    void UploadQueue::ReleaseCurrent() {
        delete m_current.pDedicatedBuffer;

        Slot slot;
        slot.commandBuffer = m_current.commandBuffer;
        slot.fence = m_current.fence;
        m_free.emplace_back(slot);

        m_current = Slot();
        m_isBegun = false;
    }
}
