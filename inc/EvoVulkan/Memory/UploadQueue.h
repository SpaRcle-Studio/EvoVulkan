//
// Created by Monika on 17.12.2026.
//

#ifndef EVOVULKAN_UPLOADQUEUE_H
#define EVOVULKAN_UPLOADQUEUE_H

#include <EvoVulkan/Types/Base/VulkanObject.h>

namespace EvoVulkan::Types {
    class Device;
    class CmdPool;
    class VmaBuffer;
}

namespace EvoVulkan::Memory {
    class Allocator;

    struct Upload {
        VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
        /// null if the staging size is zero
        uint8_t* pStaging = nullptr;
        VkBuffer stagingBuffer = VK_NULL_HANDLE;
        VkDeviceSize stagingOffset = 0;
    };

    /// Submits commands to the graphics queue without waiting for the GPU. Commands submitted to this queue later see
    /// the result, other queues must wait by WaitIdle. Not thread safe
    class DLL_EVK_EXPORT UploadQueue : public Tools::NonCopyable {
    private:
        explicit UploadQueue(Allocator* pAllocator);

    public:
        ~UploadQueue() override;

        static UploadQueue* Create(Allocator* pAllocator);

    public:
        /// A begun upload must be submitted before the next one
        bool Begin(uint64_t stagingSize, Upload& upload);
        bool Submit();

        /// Images can't be destroyed until their uploads are finished
        void WaitIdle();

    private:
        struct Slot {
            VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
            VkFence fence = VK_NULL_HANDLE;
            /// for data which does not fit into the ring
            Types::VmaBuffer* pDedicatedBuffer = nullptr;
            uint64_t stagingOffset = 0;
            uint64_t stagingSize = 0;
        };

        bool Init();

        bool AllocateSlot();
        bool AllocateStaging(uint64_t size);
        bool FindRingSpace(uint64_t size, uint64_t& offset) const;
        bool HasDedicatedBuffers() const;

        void WaitOldest();
        void ReleaseOldest();
        void ReleaseCurrent();

    private:
        Allocator* m_allocator = nullptr;
        Types::Device* m_device = nullptr;
        Types::CmdPool* m_cmdPool = nullptr;

        Types::VmaBuffer* m_pRing = nullptr;
        /// end of the last allocated region of the ring
        uint64_t m_ringHead = 0;

        /// in the order of submits
        SR_UTILS_NS::Vector<Slot> m_inFlight;
        SR_UTILS_NS::Vector<Slot> m_free;

        Slot m_current;
        bool m_isBegun = false;

    };
}

#endif //EVOVULKAN_UPLOADQUEUE_H
