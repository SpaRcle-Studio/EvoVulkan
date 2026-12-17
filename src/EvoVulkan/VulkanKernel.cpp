//
// Created by Nikita on 12.04.2021.
//

#include <EvoVulkan/VulkanKernel.h>
#include <EvoVulkan/Complexes/Shader.h>

#include <Utils/Types/Thread.h>

namespace EvoVulkan::Core {
    namespace Details {
        static const char* FrameResultToString(FrameResult result) {
            switch (result) {
                case FrameResult::None: return "None";
                case FrameResult::Success: return "Success";
                case FrameResult::Error: return "Error";
                case FrameResult::Fatal: return "Fatal";
                case FrameResult::DeviceLost: return "Device lost";
                case FrameResult::OutOfDate: return "Out of date";
                case FrameResult::Dirty: return "Dirty";
                case FrameResult::Suboptimal: return "Suboptimal";
                default: return "Unknown";
            }
        }
    }

    bool VulkanKernel::PreInit(
        const SR_UTILS_NS::String& appName,
        const SR_UTILS_NS::String& engineName,
        const SR_UTILS_NS::String& glslc,
        const SR_UTILS_NS::Vector<const char*>& instExtensions,
        const SR_UTILS_NS::Vector<const char*>& validationLayers
    ) {
        EVK_TRACY_ZONE;
        VK_GRAPH("VulkanKernel::PreInit() : pre-initializing Evo Vulkan kernel...");

        /// the function is absent in a Vulkan 1.0 loader
        uint32_t instanceVersion = VK_API_VERSION_1_0;
        if (const auto pEnumerateInstanceVersion = reinterpret_cast<PFN_vkEnumerateInstanceVersion>(vkGetInstanceProcAddr(nullptr, "vkEnumerateInstanceVersion"))) {
            pEnumerateInstanceVersion(&instanceVersion);
        }

        VK_LOG("VulkanKernel::PreInit() : vulkan version: {}.{}.{}",
            VK_API_VERSION_MAJOR(instanceVersion), VK_API_VERSION_MINOR(instanceVersion), VK_API_VERSION_PATCH(instanceVersion));

        m_appName = appName;
        m_engineName = engineName;
        m_instExtensions = instExtensions;

        Complexes::GLSLCompiler::Instance().externalCompiler = glslc;

        SR_UTILS_NS::String supportedExtensionsLog;
        for (auto&& extension : Tools::GetSupportedInstanceExtensions()) {
            supportedExtensionsLog.append("\n\t").append(extension.extensionName);
        }
        VK_LOG("VulkanKernel::PreInit() : supported instance extensions:{}", supportedExtensionsLog);

        uint32_t layersCount = 0;
        vkEnumerateInstanceLayerProperties(&layersCount, nullptr);
        SR_UTILS_NS::Vector<VkLayerProperties> availableLayers(layersCount);
        vkEnumerateInstanceLayerProperties(&layersCount, availableLayers.data());

        SR_UTILS_NS::String supportedLayersLog;
        for (auto&& layer : availableLayers) {
            supportedLayersLog.append("\n\t").append(layer.layerName);
        }
        VK_LOG("VulkanKernel::PreInit() : supported instance layers:{}", supportedLayersLog);

        for (auto&& pLayer : validationLayers) {
            bool isSupported = false;
            for (auto&& availableLayer : availableLayers) {
                isSupported |= strcmp(pLayer, availableLayer.layerName) == 0;
            }

            if (isSupported) {
                m_validationLayers.emplace_back(pLayer);
            }
            else {
                VK_WARN("VulkanKernel::PreInit() : layer {} is not supported!", pLayer);
            }
        }

        if (m_validationLayers.empty() && m_validationLayersEnabled) {
            m_validationLayersEnabled = false;
            VK_WARN("VulkanKernel::PreInit() : validation is disabled!");
        }

        VK_GRAPH("VulkanKernel::PreInit() : creating vulkan instance...");

        m_instance = Types::Instance::Create(
            m_appName,
            m_engineName,
            m_instExtensions,
            m_validationLayers,
            m_gpuAssistEnabled,
            m_validationLayersEnabled,
            m_validationDebugEnabled
        );

        if (!m_instance) {
            VK_ERROR("VulkanKernel::PreInit() : failed to create vulkan instance!");
            return false;
        }

        if (m_validationDebugEnabled) {
            m_debugMessenger = Tools::SetupDebugMessenger(*m_instance);
            if (m_debugMessenger == VK_NULL_HANDLE) {
                VK_ERROR("VulkanKernel::PreInit() : failed to setup debug messenger! Trying to continue...");
            }
        }

        m_isPreInitialized = true;

        return true;
    }

    bool VulkanKernel::Init(
        const SR_HTYPES_NS::Function<VkSurfaceKHR(const VkInstance&)>& platformCreate,
        void* windowHandle,
        const SR_UTILS_NS::Vector<const char*>& deviceExtensions,
        bool enableDynamicRendering,
        bool enableMultisampling,
        bool vsync
    ) {
        EVK_TRACY_ZONE;
        VK_GRAPH("VulkanKernel::Init() : initializing Evo Vulkan kernel...");

        if (windowHandle) {
            VK_GRAPH("VulkanKernel::Init() : creating vulkan surface...");

            const VkSurfaceKHR surface = platformCreate(*m_instance);
            if (surface == VK_NULL_HANDLE) {
                VK_ERROR("VulkanKernel::Init() : failed to create vulkan surface!");
                return false;
            }

            m_surface = Types::Surface::Create(surface, *m_instance, windowHandle);
        }
        else {
            VK_WARN("VulkanKernel::Init() : window handle is not set! Can't create a surface.");
        }

        Types::EvoDeviceCreateInfo deviceCreateInfo;
        deviceCreateInfo.pInstance = m_instance;
        deviceCreateInfo.pSurface = m_surface;
        deviceCreateInfo.multisampling = enableMultisampling;
        deviceCreateInfo.rayTracing = IsRayTracingRequired();
        deviceCreateInfo.extensions = deviceExtensions;
        deviceCreateInfo.dynamicRendering = enableDynamicRendering;
        if (m_validationLayersEnabled) {
            deviceCreateInfo.validationLayers = m_validationLayers;
        }

        m_device = Types::Device::Create(std::move(deviceCreateInfo));
        if (!m_device) {
            VK_ERROR("VulkanKernel::Init() : failed to create evo device!");
            return false;
        }

        if (!m_device->IsReady()) {
            VK_ERROR("VulkanKernel::Init() : something went wrong! Device isn't ready...");
            return false;
        }

        /// the device may support fewer samples than requested
        m_sampleCount = EVK_MIN(static_cast<uint32_t>(m_device->GetMSAASamplesCount()), m_sampleCount);

        VK_LOG("VulkanKernel::Init() : supported MSAA sample count is {}, used {}", m_device->GetMSAASamplesCount(), m_sampleCount);
        VK_LOG("VulkanKernel::Init() : depth format is {}", Tools::Convert::format_to_string(m_device->GetDepthFormat()));

        m_allocator = Memory::Allocator::Create(m_device);
        if (!m_allocator) {
            VK_ERROR("VulkanKernel::Init() : failed to create allocator!");
            return false;
        }

        m_pUploadQueue = Memory::UploadQueue::Create(m_allocator);
        if (!m_pUploadQueue) {
            VK_ERROR("VulkanKernel::Init() : failed to create upload queue!");
            return false;
        }

        m_descriptorManager = Core::DescriptorManager::Create(m_device);

        if (m_surface && !m_surface->Init(m_device)) {
            VK_ERROR("VulkanKernel::Init() : failed to initialize surface!");
            return false;
        }

        const auto graphicsIndex = static_cast<uint32_t>(m_device->GetQueues()->GetGraphicsIndex());
        const auto computeIndex = static_cast<uint32_t>(m_device->GetQueues()->GetComputeIndex());

        m_resettableCmdPool = Types::CmdPool::Create(m_device, graphicsIndex, true);
        m_computeCmdPool = Types::CmdPool::Create(m_device, computeIndex, false);
        if (!m_resettableCmdPool || !m_computeCmdPool) {
            VK_ERROR("VulkanKernel::Init() : failed to create command pools!");
            return false;
        }

        m_width = m_newWidth;
        m_height = m_newHeight;

        m_newWidth = -1;
        m_newHeight = -1;

        if (m_surface) {
            VK_GRAPH("VulkanKernel::Init() : creating vulkan swapchain with sizes: width = {}; height = {}", m_width, m_height);

            m_swapchain = Types::Swapchain::Create(*m_instance, m_surface, m_device, vsync, m_width, m_height, m_requiredSwapchainImages);
            if (!m_swapchain || !m_swapchain->IsReady()) {
                VK_ERROR("VulkanKernel::Init() : failed to create swapchain!");
                return false;
            }

            m_swapchainImages = m_swapchain->GetCountImages();
        }
        else {
            VK_LOG("VulkanKernel::Init() : surface is not created! Can't create swapchain.");
        }

        if (!CreateFrameCmdPools(m_swapchainImages)) {
            VK_ERROR("VulkanKernel::Init() : failed to create frame command pools!");
            return false;
        }

        VK_INFO("VulkanKernel::Init() : Evo Vulkan successfully initialized!");

        return true;
    }

    bool VulkanKernel::PostInit() {
        EVK_TRACY_ZONE;
        VK_INFO("VulkanKernel::PostInit() : post initializing Evo Vulkan kernel...");

        m_computeCmdBuffer = Tools::AllocateCommandBuffer(
            *m_device,
            Tools::Initializers::CommandBufferAllocateInfo(*m_computeCmdPool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1)
        );
        if (!m_computeCmdBuffer) {
            VK_ERROR("VulkanKernel::PostInit() : failed to allocate compute command buffer!");
            return false;
        }

        if (!ReCreateDrawCmdBuffers()) {
            VK_ERROR("VulkanKernel::PostInit() : failed to re-create draw command buffers!");
            return false;
        }

        if (m_swapchain) {
            VK_GRAPH("VulkanKernel::PostInit() : creating multisample target...");

            m_multisample = Types::MultisampleTarget::Create(
                m_device,
                m_allocator,
                m_swapchain->GetSurfaceWidth(),
                m_swapchain->GetSurfaceHeight(),
                { m_swapchain->GetColorFormat() },
                GetSampleCount(),
                1 /** layers count */,
                VK_IMAGE_ASPECT_STENCIL_BIT | VK_IMAGE_ASPECT_DEPTH_BIT,
                m_device->GetDepthFormat()
            );

            if (!m_multisample) {
                VK_ERROR("VulkanKernel::PostInit() : failed to create multisample!");
                return false;
            }
        }

        if (!ReCreateSynchronizations()) {
            VK_ERROR("VulkanKernel::PostInit() : failed to create synchronizations!");
            return false;
        }

        m_pipelineCache = Tools::CreatePipelineCache(*m_device);
        if (m_pipelineCache == VK_NULL_HANDLE) {
            VK_ERROR("VulkanKernel::PostInit() : failed to create pipeline cache!");
            return false;
        }

        if (!ReCreateFrameBuffers()) {
            VK_ERROR("VulkanKernel::PostInit() : failed to re-create frame buffers!");
            return false;
        }

        m_isPostInitialized = true;

        VK_LOG("VulkanKernel::PostInit() : calling custom on-complete function...");
        if (!OnComplete()) {
            VK_ERROR("VulkanKernel::PostInit() : failed to complete Evo Vulkan!");
            return false;
        }

        VK_INFO("VulkanKernel::PostInit() : Evo Vulkan successfully post-initialized!");

        m_dirty = false;

        return true;
    }

    bool VulkanKernel::Destroy() {
        VK_LOG("VulkanKernel::Destroy() : freeing Evo Vulkan kernel memory...");

        if (m_device) {
            m_device->WaitQueuesIdle();

            if (m_multisample) {
                m_multisample->Destroy();
                m_multisample->Free();
                m_multisample = nullptr;
            }

            if (m_descriptorManager) {
                m_descriptorManager->Free();
                m_descriptorManager = nullptr;
            }

            DestroyFrameBuffers();

            if (m_pipelineCache) {
                Tools::DestroyPipelineCache(*m_device, &m_pipelineCache);
            }

            DestroySynchronizations();

            if (m_renderPass.IsReady()) {
                Types::DestroyRenderPass(m_device, &m_renderPass);
            }

            DestroyDrawCmdBuffers();

            if (m_computeCmdBuffer) {
                Tools::FreeCommandBuffer(*m_device, *m_computeCmdPool, &m_computeCmdBuffer);
            }
        }

        SR_SAFE_DELETE_PTR(m_swapchain);
        SR_SAFE_DELETE_PTR(m_surface);
        SR_SAFE_DELETE_PTR(m_computeCmdPool);
        SR_SAFE_DELETE_PTR(m_resettableCmdPool);

        for (auto&& pCmdPool : m_frameCmdPools) {
            delete pCmdPool;
        }
        m_frameCmdPools.clear();

        SR_SAFE_DELETE_PTR(m_pUploadQueue);
        SR_SAFE_DELETE_PTR(m_allocator);
        SR_SAFE_DELETE_PTR(m_device);

        if (m_debugMessenger != VK_NULL_HANDLE) {
            Tools::DestroyDebugUtilsMessengerEXT(*m_instance, m_debugMessenger, nullptr);
            m_debugMessenger = VK_NULL_HANDLE;
        }

        SR_SAFE_DELETE_PTR(m_instance);

        VK_LOG("VulkanKernel::Destroy() : all resources are freed!");

        return true;
    }

    bool VulkanKernel::CreateFrameCmdPools(uint32_t count) {
        const auto graphicsIndex = static_cast<uint32_t>(m_device->GetQueues()->GetGraphicsIndex());

        while (m_frameCmdPools.size() < count) {
            auto&& pCmdPool = Types::CmdPool::Create(m_device, graphicsIndex, false);
            if (!pCmdPool) {
                VK_ERROR("VulkanKernel::CreateFrameCmdPools() : failed to create command pool for frame {}!", m_frameCmdPools.size());
                return false;
            }
            m_frameCmdPools.emplace_back(pCmdPool);
        }

        return true;
    }

    bool VulkanKernel::ReCreateDrawCmdBuffers() {
        EVK_TRACY_ZONE;

        DestroyDrawCmdBuffers();

        const uint32_t count = m_swapchain ? m_swapchain->GetCountImages() : 0;
        if (!CreateFrameCmdPools(count)) {
            return false;
        }

        for (uint32_t i = 0; i < count; ++i) {
            auto&& commandBuffer = m_drawCmdBuffs.emplace_back(Tools::AllocateCommandBuffer(
                *m_device,
                Tools::Initializers::CommandBufferAllocateInfo(*m_frameCmdPools[i], VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1)
            ));

            if (!commandBuffer) {
                VK_ERROR("VulkanKernel::ReCreateDrawCmdBuffers() : failed to allocate draw command buffer for frame {}!", i);
                return false;
            }
        }

        return true;
    }

    void VulkanKernel::DestroyDrawCmdBuffers() {
        for (uint32_t i = 0; i < m_drawCmdBuffs.size(); ++i) {
            if (m_drawCmdBuffs[i]) {
                Tools::FreeCommandBuffer(*m_device, *m_frameCmdPools[i], &m_drawCmdBuffs[i]);
            }
        }
        m_drawCmdBuffs.clear();
    }

    bool VulkanKernel::ReCreateFrameBuffers() {
        EVK_TRACY_ZONE;

        if (!m_swapchain) {
            return true;
        }

        const uint32_t width = m_swapchain->GetSurfaceWidth();
        const uint32_t height = m_swapchain->GetSurfaceHeight();

        m_multisample->SetSampleCount(GetSampleCount());
        if (!m_multisample->ReCreate(width, height)) {
            VK_ERROR("VulkanKernel::ReCreateFrameBuffers() : failed to re-create multisample target!");
            return false;
        }

        DestroyFrameBuffers();

        if (m_renderPass.IsReady()) {
            Types::DestroyRenderPass(m_device, &m_renderPass);
        }

        m_renderPass = Types::CreateSwapchainRenderPass(
            m_device,
            m_swapchain,
            GetSampleCount(),
            VK_IMAGE_ASPECT_STENCIL_BIT | VK_IMAGE_ASPECT_DEPTH_BIT,
            m_device->GetDepthFormat()
        );

        if (!m_renderPass.IsReady()) {
            VK_ERROR("VulkanKernel::ReCreateFrameBuffers() : failed to create render pass!");
            return false;
        }

        SR_UTILS_NS::Vector<VkImageView> attachments;
        if (IsMultisamplingEnabled()) {
            attachments.push_back(m_multisample->GetResolve(0));
        }
        const uint32_t swapchainAttachment = static_cast<uint32_t>(attachments.size());
        attachments.push_back(VK_NULL_HANDLE);
        attachments.push_back(m_multisample->GetDepth());

        VkFramebufferCreateInfo frameBufferCreateInfo = {};
        frameBufferCreateInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        frameBufferCreateInfo.renderPass = m_renderPass.m_self;
        frameBufferCreateInfo.attachmentCount = static_cast<uint32_t>(attachments.size());
        frameBufferCreateInfo.pAttachments = attachments.data();
        frameBufferCreateInfo.width = width;
        frameBufferCreateInfo.height = height;
        frameBufferCreateInfo.layers = 1;

        for (uint32_t i = 0; i < m_swapchain->GetCountImages(); ++i) {
            attachments[swapchainAttachment] = m_swapchain->GetBuffers()[i].m_view;

            VkFramebuffer frameBuffer = VK_NULL_HANDLE;
            const VkResult result = vkCreateFramebuffer(*m_device, &frameBufferCreateInfo, nullptr, &frameBuffer);
            if (result != VK_SUCCESS) {
                VK_ERROR("VulkanKernel::ReCreateFrameBuffers() : failed to create vulkan frame buffer! Reason: {}", Tools::Convert::result_to_description(result));
                return false;
            }
            m_frameBuffers.push_back(frameBuffer);
        }

        return true;
    }

    void VulkanKernel::DestroyFrameBuffers() {
        for (auto&& frameBuffer : m_frameBuffers) {
            vkDestroyFramebuffer(*m_device, frameBuffer, nullptr);
        }
        m_frameBuffers.clear();
    }

    bool VulkanKernel::ReCreateSynchronizations() {
        EVK_TRACY_ZONE;

        const uint32_t framesCount = GetMaxFramesInFlight();
        const uint32_t imagesCount = m_swapchain ? m_swapchain->GetCountImages() : 0;

        for (uint32_t i = framesCount; i < m_frames.size(); ++i) {
            Tools::DestroyVulkanSemaphore(*m_device, &m_frames[i].imageAvailable);
            Tools::DestroyVulkanFence(*m_device, &m_frames[i].inFlightFence);
        }
        m_frames.resize(framesCount);

        for (uint32_t i = imagesCount; i < m_renderFinished.size(); ++i) {
            Tools::DestroyVulkanSemaphore(*m_device, &m_renderFinished[i]);
        }
        m_renderFinished.resize(imagesCount, VK_NULL_HANDLE);

        for (auto&& frame : m_frames) {
            /// the semaphore stays signaled if the acquired image was not submitted
            if (frame.imageAvailable != VK_NULL_HANDLE) {
                Tools::DestroyVulkanSemaphore(*m_device, &frame.imageAvailable);
            }
            frame.imageAvailable = Tools::CreateVulkanSemaphore(*m_device);

            if (frame.inFlightFence == VK_NULL_HANDLE) {
                frame.inFlightFence = Tools::CreateVulkanFence(*m_device, VK_FENCE_CREATE_SIGNALED_BIT);
            }
            if (!frame.imageAvailable || !frame.inFlightFence) {
                VK_ERROR("VulkanKernel::ReCreateSynchronizations() : failed to create frame synchronization objects!");
                return false;
            }
        }

        for (auto&& semaphore : m_renderFinished) {
            if (semaphore == VK_NULL_HANDLE) {
                semaphore = Tools::CreateVulkanSemaphore(*m_device);
            }
            if (!semaphore) {
                VK_ERROR("VulkanKernel::ReCreateSynchronizations() : failed to create render finished semaphore!");
                return false;
            }
        }

        m_imagesInFlight.assign(imagesCount, VK_NULL_HANDLE);
        m_submitInfo = SubmitInfo();

        if (m_frameIndex >= framesCount) {
            m_frameIndex = 0;
        }

        if (m_imageIndex >= imagesCount) {
            m_imageIndex = 0;
        }

        return true;
    }

    bool VulkanKernel::RestoreAfterFailedSubmit() {
        EVK_TRACY_ZONE;

        FrameSync& frame = m_frames[m_frameIndex];

        /// nothing will wait for the semaphore signaled by the acquire and nothing will signal the reset fence
        Tools::DestroyVulkanSemaphore(*m_device, &frame.imageAvailable);
        Tools::DestroyVulkanFence(*m_device, &frame.inFlightFence);

        frame.imageAvailable = Tools::CreateVulkanSemaphore(*m_device);
        frame.inFlightFence = Tools::CreateVulkanFence(*m_device, VK_FENCE_CREATE_SIGNALED_BIT);
        if (!frame.imageAvailable || !frame.inFlightFence) {
            VK_ERROR("VulkanKernel::RestoreAfterFailedSubmit() : failed to create frame synchronization objects!");
            return false;
        }

        /// an acquired image is returned without a present only together with its swapchain
        return ReCreate(FrameResult::Dirty);
    }

    void VulkanKernel::DestroySynchronizations() {
        for (auto&& frame : m_frames) {
            Tools::DestroyVulkanSemaphore(*m_device, &frame.imageAvailable);
            Tools::DestroyVulkanFence(*m_device, &frame.inFlightFence);
        }
        m_frames.clear();

        for (auto&& semaphore : m_renderFinished) {
            Tools::DestroyVulkanSemaphore(*m_device, &semaphore);
        }
        m_renderFinished.clear();

        m_imagesInFlight.clear();
    }

    RenderResult VulkanKernel::NextFrame() {
        return Render();
    }

    void VulkanKernel::WaitDeviceIdle() {
        if (m_device) {
            vkDeviceWaitIdle(*m_device);
        }
    }

    void VulkanKernel::WaitAllFences() {
        for (auto&& frame : m_frames) {
            if (!m_device->WaitForFence(frame.inFlightFence)) {
                return;
            }
        }

        if (m_pUploadQueue) {
            m_pUploadQueue->WaitIdle();
        }
    }

    FrameResult VulkanKernel::PrepareFrame() {
        EVK_TRACY_ZONE;

        if (m_autoSwapChainResize && m_swapchain && m_newWidth > 0 && m_newHeight > 0) {
            if (static_cast<uint32_t>(m_newWidth) != m_swapchain->GetSurfaceWidth() ||
                static_cast<uint32_t>(m_newHeight) != m_swapchain->GetSurfaceHeight()
            ) {
                ReCreate(FrameResult::OutOfDate);
            }
            else {
                m_newWidth = -1;
                m_newHeight = -1;
            }
        }

        if (!m_swapchain) {
            return FrameResult::Success;
        }

        FrameSync& frame = m_frames[m_frameIndex];

        {
            EVK_TRACY_ZONE_N("Wait for in-flight fence");
            EVK_TRACY_ZONE_COLOR(0xffa500);
            if (!m_device->WaitForFence(frame.inFlightFence)) {
                return FrameResult::DeviceLost;
            }
        }

        const VkResult result = m_swapchain->AcquireNextImage(frame.imageAvailable, &m_imageIndex);
        if (result == VK_TIMEOUT || result == VK_NOT_READY) {
            return FrameResult::None;
        }

    #ifdef EVK_ANDROID
        if (result == VK_ERROR_SURFACE_LOST_KHR) {
            return FrameResult::OutOfDate;
        }
    #endif

        if (result == VK_ERROR_OUT_OF_DATE_KHR) {
            return FrameResult::OutOfDate;
        }

        if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR) {
            VK_ERROR("VulkanKernel::PrepareFrame() : failed to acquire next image! Reason: {}", Tools::Convert::result_to_description(result));
            return result == VK_ERROR_DEVICE_LOST ? FrameResult::DeviceLost : FrameResult::Error;
        }

        /// the swapchain may return an image which is still used by another frame in flight
        if (m_imagesInFlight[m_imageIndex] != VK_NULL_HANDLE) {
            EVK_TRACY_ZONE_N("Wait for image in-flight fence");
            EVK_TRACY_ZONE_COLOR(0xff4500);
            if (!m_device->WaitForFence(m_imagesInFlight[m_imageIndex])) {
                return FrameResult::DeviceLost;
            }
        }

        m_imagesInFlight[m_imageIndex] = frame.inFlightFence;

        return result == VK_SUBOPTIMAL_KHR ? FrameResult::Suboptimal : FrameResult::Success;
    }

    FrameResult VulkanKernel::WaitIdle() {
        /// vkQueueWaitIdle has no timeout: it does not return if the GPU hangs
        const VkResult result = vkQueueWaitIdle(m_device->GetQueues()->GetGraphicsQueue());
        if (result == VK_SUCCESS) {
            return FrameResult::Success;
        }

        VK_ERROR("VulkanKernel::WaitIdle() : failed to queue wait idle! Reason: {}", Tools::Convert::result_to_description(result));

        return result == VK_ERROR_DEVICE_LOST ? FrameResult::DeviceLost : FrameResult::Error;
    }

    void VulkanKernel::WaitComputeIdle() {
        if (!m_computeCmdBuffer) {
            VK_WARN("VulkanKernel::WaitComputeIdle() : compute command buffer is not allocated!");
            return;
        }

        m_pUploadQueue->WaitIdle();

        VkSubmitInfo submitInfo = Tools::Initializers::SubmitInfo();
        submitInfo.commandBufferCount = 1;
        submitInfo.pCommandBuffers = &m_computeCmdBuffer;

        vkQueueSubmit(m_device->GetQueues()->GetComputeQueue(), 1, &submitInfo, VK_NULL_HANDLE);
        vkQueueWaitIdle(m_device->GetQueues()->GetComputeQueue());
    }

    FrameResult VulkanKernel::SubmitFrame() {
        return QueuePresent();
    }

    FrameResult VulkanKernel::QueuePresent() {
        const VkResult result = m_swapchain->QueuePresent(m_device->GetQueues()->GetPresentQueue(), m_imageIndex, m_renderFinished[m_imageIndex]);

        switch (result) {
            case VK_SUCCESS:
                return FrameResult::Success;
            case VK_SUBOPTIMAL_KHR:
                return FrameResult::Suboptimal;
        #ifdef EVK_ANDROID
            case VK_ERROR_SURFACE_LOST_KHR:
        #endif
            case VK_ERROR_OUT_OF_DATE_KHR:
                return FrameResult::OutOfDate;
            default:
                VK_ERROR("VulkanKernel::QueuePresent() : failed to queue present! Reason: {}", Tools::Convert::result_to_description(result));
                return result == VK_ERROR_DEVICE_LOST ? FrameResult::DeviceLost : FrameResult::Error;
        }
    }

    bool VulkanKernel::ReCreate(FrameResult reason) {
        EVK_TRACY_ZONE;

        VK_LOG("VulkanKernel::ReCreate() : pending size = {}x{}, reason = {}", m_newWidth, m_newHeight, Details::FrameResultToString(reason));

        for (auto&& fence : m_imagesInFlight) {
            fence = VK_NULL_HANDLE;
        }

        const bool isSurfaceChanged = reason == FrameResult::OutOfDate || reason == FrameResult::Suboptimal;

        if (isSurfaceChanged && !m_autoSwapChainResize) {
            /// the window reports the new size, otherwise sizes of the surface and the swapchain differ
            while (true) {
                EVK_TRACY_ZONE_N("Wait for window resize");

                {
                    std::lock_guard<std::recursive_mutex> lock(m_mutex);

                    PollWindowEvents();

                    if (!IsWindowValid()) {
                        VK_LOG("VulkanKernel::ReCreate() : window was closed.");
                        break;
                    }

                    if (m_newWidth != -1 && m_newHeight != -1) {
                        break;
                    }
                }

                SR_HTYPES_NS::Thread::Sleep(1);
            }
        }

        if (isSurfaceChanged && !m_isPostInitialized) {
            VK_ERROR("VulkanKernel::ReCreate() : kernel is not ready!");
            return false;
        }

        WaitAllFences();

        /// vkDeviceWaitIdle has no timeout: it does not return if the GPU hangs
        if (m_device->IsLost()) {
            return false;
        }
        vkDeviceWaitIdle(*m_device);

        if (isSurfaceChanged) {
            std::lock_guard<std::recursive_mutex> lock(m_mutex);

            /// the surface may become out of date without a new size of the window
            if (m_newWidth > 0 && m_newHeight > 0) {
                m_width = m_newWidth;
                m_height = m_newHeight;
            }

            m_newWidth = -1;
            m_newHeight = -1;
        }

        if (!m_swapchain->SurfaceIsAvailable()) {
            return true;
        }

        if (!m_swapchain->ReSetup(m_width, m_height, m_requiredSwapchainImages)) {
            VK_ERROR("VulkanKernel::ReCreate() : failed to re-setup swapchain!");
            return false;
        }

        m_swapchainImages = m_swapchain->GetCountImages();

        if (m_drawCmdBuffs.size() != m_swapchainImages) {
            VK_LOG("VulkanKernel::ReCreate() : swapchain images count changed from {} to {}", m_drawCmdBuffs.size(), m_swapchainImages);

            if (!ReCreateDrawCmdBuffers()) {
                VK_ERROR("VulkanKernel::ReCreate() : failed to re-create draw command buffers!");
                return false;
            }
        }

        if (!ReCreateFrameBuffers()) {
            VK_ERROR("VulkanKernel::ReCreate() : failed to re-create frame buffers!");
            return false;
        }

        if (!OnResize()) {
            VK_ERROR("VulkanKernel::ReCreate() : failed to resize inherited class!");
            return false;
        }

        if (!ReCreateSynchronizations()) {
            VK_ERROR("VulkanKernel::ReCreate() : failed to re-create synchronizations!");
            return false;
        }

        if (!BuildCmdBuffers()) {
            VK_ERROR("VulkanKernel::ReCreate() : failed to build command buffer!");
            return false;
        }

        m_dirty = false;

        return true;
    }

    void VulkanKernel::SetMultisampling(uint32_t sampleCount) {
        if (m_sampleCount == sampleCount) {
            return;
        }

        m_sampleCount = sampleCount;

        if (m_device) {
            const uint32_t maxSampleCount = m_device->GetMSAASamplesCount();
            m_sampleCount = m_sampleCount == 0 ? maxSampleCount : EVK_MIN(m_sampleCount, maxSampleCount);
        }

        m_dirty = true;
    }

    void VulkanKernel::SetSize(uint32_t width, uint32_t height) {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);

        const auto signedWidth = static_cast<int32_t>(width);
        const auto signedHeight = static_cast<int32_t>(height);
        if ((m_newWidth == signedWidth && m_newHeight == signedHeight) ||
            (m_autoSwapChainResize && m_newWidth == -1 && m_newHeight == -1 && m_width == width && m_height == height)
        ) {
            return;
        }

        m_newWidth = signedWidth;
        m_newHeight = signedHeight;

        const bool isPaused = m_newHeight == 0 || m_newWidth == 0;
        if (isPaused != m_paused) {
            m_paused = isPaused;
            VK_LOG("VulkanKernel::SetSize() : window has been {}!", m_paused ? "collapsed" : "expanded");
        }
    }

    void VulkanKernel::SetSwapchainImagesCount(uint32_t count) {
        m_requiredSwapchainImages = count;
        m_dirty = true;
    }

    void VulkanKernel::SetGUIEnabled(bool enabled) {
        m_GUIEnabled = enabled;
        VK_LOG("VulkanKernel::SetGUIEnabled() : gui is {}!", m_GUIEnabled ? "enabled" : "disabled");
    }

    bool VulkanKernel::SetValidationLayersEnabled(bool value) {
        if (m_isPreInitialized) {
            VK_ERROR("VulkanKernel::SetValidationLayersEnabled() : at this stage it is not possible to set this parameter!");
            return false;
        }

        m_validationLayersEnabled = value;

        return true;
    }

    bool VulkanKernel::SetValidationDebugEnabled(bool value) {
        if (m_isPreInitialized) {
            VK_ERROR("VulkanKernel::SetValidationDebugEnabled() : at this stage it is not possible to set this parameter!");
            return false;
        }

        m_validationDebugEnabled = value;

        return true;
    }

    bool VulkanKernel::SetGPUAssistEnabled(bool value) {
        if (m_isPreInitialized) {
            VK_ERROR("VulkanKernel::SetGPUAssistEnabled() : at this stage it is not possible to set this parameter!");
            return false;
        }

        m_gpuAssistEnabled = value;

        return true;
    }

    DescriptorManager* VulkanKernel::GetDescriptorManager() const {
        if (!m_descriptorManager) {
            VK_ERROR("VulkanKernel::GetDescriptorManager() : descriptor manager is nullptr!");
        }
        return m_descriptorManager;
    }

    uint8_t VulkanKernel::GetMaxFramesInFlight() const noexcept {
        constexpr uint32_t maxFramesInFlight = 3;
        return static_cast<uint8_t>(m_swapchain ? EVK_MIN(maxFramesInFlight, m_swapchain->GetCountImages()) : maxFramesInFlight);
    }
}
