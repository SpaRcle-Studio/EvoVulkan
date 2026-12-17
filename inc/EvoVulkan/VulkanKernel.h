//
// Created by Nikita on 12.04.2021.
//

#ifndef EVOVULKAN_VULKANKERNEL_H
#define EVOVULKAN_VULKANKERNEL_H

#include <EvoVulkan/Memory/Allocator.h>
#include <EvoVulkan/Memory/UploadQueue.h>

#include <EvoVulkan/Tools/VulkanTools.h>
#include <EvoVulkan/Tools/VulkanInsert.h>
#include <EvoVulkan/Tools/SubmitInfo.h>

#include <EvoVulkan/Types/Instance.h>
#include <EvoVulkan/Types/RenderPass.h>

#include <EvoVulkan/DescriptorManager.h>
#include <EvoVulkan/Complexes/Framebuffer.h>

#include <EvoVulkan/Types/MultisampleTarget.h>

namespace EvoVulkan::Core {
    enum class FrameResult : uint8_t {
        None,
        Success,
        Error,
        Fatal,
        DeviceLost,
        OutOfDate,
        Dirty,
        Suboptimal
    };

    enum class RenderResult : uint8_t {
        None,
        Success,
        Error,
        Fatal,
        DeviceLost
    };

    class DLL_EVK_EXPORT VulkanKernel : public Tools::NonCopyable {
    protected:
        struct FrameSync {
            /// signaled by the acquire of a swapchain image
            VkSemaphore imageAvailable = VK_NULL_HANDLE;
            /// signaled when the submitted frame is finished by the GPU
            VkFence inFlightFence = VK_NULL_HANDLE;
        };

    protected:
        VulkanKernel() = default;

    public:
        ~VulkanKernel() override = default;

    public:
        virtual bool PreInit(
            const SR_UTILS_NS::String& appName,
            const SR_UTILS_NS::String& engineName,
            const SR_UTILS_NS::String& glslc,
            const SR_UTILS_NS::Vector<const char*>& instExtensions,
            const SR_UTILS_NS::Vector<const char*>& validationLayers
        );

        virtual bool Init(
            const SR_HTYPES_NS::Function<VkSurfaceKHR(const VkInstance&)>& platformCreate,
            void* windowHandle,
            const SR_UTILS_NS::Vector<const char*>& deviceExtensions,
            bool enableDynamicRendering,
            bool enableMultisampling,
            bool vsync
        );

        virtual bool PostInit();
        virtual bool Destroy();

        virtual bool ReCreate(FrameResult reason);

        virtual FrameResult PrepareFrame();
        virtual RenderResult NextFrame();
        virtual FrameResult SubmitFrame();
        virtual FrameResult QueuePresent();

        virtual FrameResult WaitIdle();
        virtual void WaitAllFences();
        virtual void WaitDeviceIdle();
        virtual void WaitComputeIdle();

        virtual bool BuildCmdBuffers() = 0;
        virtual bool OnResize() = 0;
        virtual bool OnComplete() { return true; }

        virtual void PollWindowEvents() { }
        virtual void SetGUIEnabled(bool enabled);

        EVK_NODISCARD virtual bool IsWindowValid() const { return true; }
        EVK_NODISCARD virtual bool IsRayTracingRequired() const noexcept { return false; }

        void SetAutoSwapChainResize(bool enabled) { m_autoSwapChainResize = enabled; }
        void SetMultisampling(uint32_t sampleCount);
        void SetSwapchainImagesCount(uint32_t count);
        void SetSize(uint32_t width, uint32_t height);

        bool SetValidationLayersEnabled(bool value);
        bool SetValidationDebugEnabled(bool value);
        bool SetGPUAssistEnabled(bool value);

    public:
        EVK_NODISCARD VkInstance GetInstance() const { return *m_instance; }
        EVK_NODISCARD VkPipelineCache GetPipelineCache() const noexcept { return m_pipelineCache; }
        EVK_NODISCARD Types::Device* GetDevice() const { return m_device; }
        EVK_NODISCARD Memory::Allocator* GetAllocator() const { return m_allocator; }
        EVK_NODISCARD Core::DescriptorManager* GetDescriptorManager() const;
        EVK_NODISCARD Types::MultisampleTarget* GetMultisampleTarget() const { return m_multisample; }
        EVK_NODISCARD Types::Swapchain* GetSwapchain() const { return m_swapchain; }
        EVK_NODISCARD Types::Surface* GetSurface() const { return m_surface; }
        EVK_NODISCARD Types::RenderPass GetRenderPass() const noexcept { return m_renderPass; }

        EVK_NODISCARD Memory::UploadQueue* GetUploadQueue() const { return m_pUploadQueue; }
        EVK_NODISCARD Types::CmdPool* GetResettableCmdPool() const { return m_resettableCmdPool; }
        EVK_NODISCARD Types::CmdPool* GetComputeCmdPool() const { return m_computeCmdPool; }
        EVK_NODISCARD Types::CmdPool* GetCurrentFrameCmdPool() const { return m_frameCmdPools[m_imageIndex]; }
        EVK_NODISCARD VkCommandBuffer GetComputeCmdBuffer() const { return m_computeCmdBuffer; }

        EVK_NODISCARD VkViewport GetViewport() const noexcept { return Tools::Initializers::Viewport((float)m_width, (float)m_height, 0.0f, 1.0f); }
        EVK_NODISCARD VkRect2D GetScissor() const noexcept { return Tools::Initializers::Rect2D(0, 0, m_width, m_height); }
        EVK_NODISCARD VkRect2D GetRenderArea() const noexcept { return { VkOffset2D(), { m_width, m_height } }; }

        EVK_NODISCARD bool HasErrors() const noexcept { return m_hasErrors; }
        EVK_NODISCARD bool IsDirty() const noexcept { return m_dirty; }
        EVK_NODISCARD bool IsGUIEnabled() const { return m_GUIEnabled; }
        EVK_NODISCARD bool IsMultisamplingEnabled() const noexcept { return m_sampleCount > 1; }
        EVK_NODISCARD bool IsValidationLayersEnabled() const { return m_validationLayersEnabled; }

        EVK_NODISCARD uint8_t GetSampleCount() const { return static_cast<uint8_t>(m_sampleCount); }
        EVK_NODISCARD uint32_t GetCountBuildIterations() const { return m_swapchain->GetCountImages(); }
        EVK_NODISCARD uint16_t GetSwapchainImagesCount() const noexcept { return static_cast<uint16_t>(m_swapchainImages); }
        EVK_NODISCARD uint8_t GetCurrentFrameIndex() const noexcept { return static_cast<uint8_t>(m_frameIndex); }
        EVK_NODISCARD uint8_t GetCurrentImageIndex() const noexcept { return static_cast<uint8_t>(m_imageIndex); }
        EVK_NODISCARD uint8_t GetMaxFramesInFlight() const noexcept;

    protected:
        virtual RenderResult Render() { return RenderResult::Fatal; }

        /// Must be called if the frame with an acquired image is not submitted
        bool RestoreAfterFailedSubmit();

    private:
        bool CreateFrameCmdPools(uint32_t count);

        bool ReCreateDrawCmdBuffers();
        void DestroyDrawCmdBuffers();

        bool ReCreateFrameBuffers();
        void DestroyFrameBuffers();

        bool ReCreateSynchronizations();
        void DestroySynchronizations();

    public:
        SR_UTILS_NS::Vector<VkCommandBuffer> m_drawCmdBuffs;
        SR_UTILS_NS::Vector<VkFramebuffer> m_frameBuffers;

    protected:
        std::recursive_mutex m_mutex;

        bool m_autoSwapChainResize = false;
        bool m_hasErrors = false;
        bool m_paused = false;
        bool m_dirty = false;
        bool m_GUIEnabled = false;

        /// -1 - there is no new size to apply
        int32_t m_newWidth = -1;
        int32_t m_newHeight = -1;

        uint32_t m_width = 0;
        uint32_t m_height = 0;
        uint32_t m_swapchainImages = 0;
        uint32_t m_requiredSwapchainImages = 0;
        uint32_t m_sampleCount = 1;

        Types::RenderPass m_renderPass;
        VkPipelineCache m_pipelineCache = VK_NULL_HANDLE;

        Types::Instance* m_instance = nullptr;
        Types::Device* m_device = nullptr;
        Memory::Allocator* m_allocator = nullptr;
        Types::Surface* m_surface = nullptr;
        Types::Swapchain* m_swapchain = nullptr;
        Types::MultisampleTarget* m_multisample = nullptr;
        Core::DescriptorManager* m_descriptorManager = nullptr;

        Memory::UploadQueue* m_pUploadQueue = nullptr;
        Types::CmdPool* m_resettableCmdPool = nullptr;
        Types::CmdPool* m_computeCmdPool = nullptr;
        /// one pool for every swapchain image
        SR_UTILS_NS::Vector<Types::CmdPool*> m_frameCmdPools;
        VkCommandBuffer m_computeCmdBuffer = VK_NULL_HANDLE;

        SubmitInfo m_submitInfo;

        SR_UTILS_NS::Vector<FrameSync> m_frames;
        /// one semaphore for every swapchain image: the present of an image waits for it
        SR_UTILS_NS::Vector<VkSemaphore> m_renderFinished;
        /// fences of the frames that use swapchain images, not owned
        SR_UTILS_NS::Vector<VkFence> m_imagesInFlight;

        uint32_t m_frameIndex = 0;
        uint32_t m_imageIndex = 0;

    private:
        SR_UTILS_NS::Vector<const char*> m_instExtensions;
        SR_UTILS_NS::Vector<const char*> m_validationLayers;

        SR_UTILS_NS::String m_appName = "Unknown";
        SR_UTILS_NS::String m_engineName = "NoEngine";

        VkDebugUtilsMessengerEXT m_debugMessenger = VK_NULL_HANDLE;

        bool m_gpuAssistEnabled = false;
        bool m_validationLayersEnabled = false;
        bool m_validationDebugEnabled = false;

        bool m_isPreInitialized = false;
        bool m_isPostInitialized = false;

    };
}

#endif //EVOVULKAN_VULKANKERNEL_H
