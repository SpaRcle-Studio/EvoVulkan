//
// Created by Monika on 17.12.2026.
//

#include <EvoVulkan/Types/RenderPass.h>
#include <EvoVulkan/Tools/VulkanTools.h>

namespace EvoVulkan::Types {
    namespace Details {
        static VkAttachmentReference2 MakeAttachmentReference(uint32_t attachment, VkImageLayout layout) {
            VkAttachmentReference2 reference = {};
            reference.sType = VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2;
            reference.attachment = attachment;
            reference.layout = layout;
            return reference;
        }

        static VkSubpassDependency2 MakeSubpassDependency(
            uint32_t srcSubpass,
            uint32_t dstSubpass,
            VkPipelineStageFlags srcStage,
            VkPipelineStageFlags dstStage,
            VkAccessFlags srcAccess,
            VkAccessFlags dstAccess
        ) {
            VkSubpassDependency2 dependency = {};
            dependency.sType = VK_STRUCTURE_TYPE_SUBPASS_DEPENDENCY_2;
            dependency.srcSubpass = srcSubpass;
            dependency.dstSubpass = dstSubpass;
            dependency.srcStageMask = srcStage;
            dependency.dstStageMask = dstStage;
            dependency.srcAccessMask = srcAccess;
            dependency.dstAccessMask = dstAccess;
            dependency.dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;
            return dependency;
        }

        static SR_UTILS_NS::Vector<VkAttachmentReference> ConvertReferences(const VkAttachmentReference2* pReferences, uint32_t count) {
            SR_UTILS_NS::Vector<VkAttachmentReference> references;
            references.reserve(count);
            for (uint32_t i = 0; i < count; ++i) {
                references.push_back(VkAttachmentReference { pReferences[i].attachment, pReferences[i].layout });
            }
            return references;
        }

        /// For devices without vkCreateRenderPass2: depth resolve is not available there
        static VkResult CreateRenderPassVersion1(VkDevice device, const VkRenderPassCreateInfo2& createInfo, VkRenderPass* pRenderPass) {
            const VkSubpassDescription2& subpass = createInfo.pSubpasses[0];

            const auto colorReferences = ConvertReferences(subpass.pColorAttachments, subpass.colorAttachmentCount);
            const auto resolveReferences = ConvertReferences(subpass.pResolveAttachments, subpass.pResolveAttachments ? subpass.colorAttachmentCount : 0);
            const auto depthReferences = ConvertReferences(subpass.pDepthStencilAttachment, subpass.pDepthStencilAttachment ? 1 : 0);

            VkSubpassDescription subpassVersion1 = {};
            subpassVersion1.pipelineBindPoint = subpass.pipelineBindPoint;
            subpassVersion1.colorAttachmentCount = subpass.colorAttachmentCount;
            subpassVersion1.pColorAttachments = colorReferences.data();
            subpassVersion1.pResolveAttachments = resolveReferences.empty() ? nullptr : resolveReferences.data();
            subpassVersion1.pDepthStencilAttachment = depthReferences.empty() ? nullptr : depthReferences.data();

            SR_UTILS_NS::Vector<VkSubpassDependency> dependencies;
            dependencies.reserve(createInfo.dependencyCount);
            for (uint32_t i = 0; i < createInfo.dependencyCount; ++i) {
                const VkSubpassDependency2& dependency = createInfo.pDependencies[i];
                dependencies.push_back(VkSubpassDependency {
                    dependency.srcSubpass, dependency.dstSubpass,
                    dependency.srcStageMask, dependency.dstStageMask,
                    dependency.srcAccessMask, dependency.dstAccessMask,
                    dependency.dependencyFlags
                });
            }

            SR_UTILS_NS::Vector<VkAttachmentDescription> attachments;
            attachments.reserve(createInfo.attachmentCount);
            for (uint32_t i = 0; i < createInfo.attachmentCount; ++i) {
                const VkAttachmentDescription2& attachment = createInfo.pAttachments[i];
                attachments.push_back(VkAttachmentDescription {
                    attachment.flags, attachment.format, attachment.samples,
                    attachment.loadOp, attachment.storeOp,
                    attachment.stencilLoadOp, attachment.stencilStoreOp,
                    attachment.initialLayout, attachment.finalLayout
                });
            }

            VkRenderPassCreateInfo createInfoVersion1 = {};
            createInfoVersion1.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
            createInfoVersion1.attachmentCount = static_cast<uint32_t>(attachments.size());
            createInfoVersion1.pAttachments = attachments.data();
            createInfoVersion1.subpassCount = 1;
            createInfoVersion1.pSubpasses = &subpassVersion1;
            createInfoVersion1.dependencyCount = static_cast<uint32_t>(dependencies.size());
            createInfoVersion1.pDependencies = dependencies.data();

            return vkCreateRenderPass(device, &createInfoVersion1, nullptr, pRenderPass);
        }
    }

    void DestroyRenderPass(const Device* pDevice, RenderPass* pRenderPass) {
        EVK_TRACY_ZONE;
        VK_LOG("Types::DestroyRenderPass() : destroy vulkan render pass...");

        if (!pRenderPass || !pRenderPass->IsReady()) {
            VK_ERROR("Types::DestroyRenderPass() : render pass is nullptr!");
            return;
        }

        vkDestroyRenderPass(*pDevice, pRenderPass->m_self, nullptr);
        *pRenderPass = RenderPass();
    }

    RenderPass CreateSwapchainRenderPass(
        const Device* pDevice,
        const Swapchain* pSwapchain,
        uint8_t sampleCount,
        VkImageAspectFlags depthAspect,
        VkFormat depthFormat
    ) {
        SR_UTILS_NS::Vector<VkAttachmentDescription2> attachments;

        VkAttachmentDescription2 attachment = {};
        attachment.sType = VK_STRUCTURE_TYPE_ATTACHMENT_DESCRIPTION_2;
        attachment.format = pSwapchain->GetColorFormat();
        attachment.samples = Tools::Convert::IntToSampleCount(sampleCount);
        attachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        attachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        attachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        attachments.push_back(attachment);

        if (sampleCount > 1) {
            attachment.samples = VK_SAMPLE_COUNT_1_BIT;
            attachment.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            attachments.push_back(attachment);
        }

        if (depthAspect != Tools::Initializers::EVK_IMAGE_ASPECT_NONE) {
            attachment.format = depthFormat;
            attachment.samples = Tools::Convert::IntToSampleCount(sampleCount);
            attachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
            attachment.storeOp = sampleCount > 1 ? VK_ATTACHMENT_STORE_OP_DONT_CARE : VK_ATTACHMENT_STORE_OP_STORE;
            attachment.stencilLoadOp = sampleCount > 1 ? VK_ATTACHMENT_LOAD_OP_DONT_CARE : VK_ATTACHMENT_LOAD_OP_CLEAR;
            attachment.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            attachments.push_back(attachment);
        }

        return CreateRenderPass(pDevice, attachments, sampleCount, depthAspect, depthFormat);
    }

    RenderPass CreateRenderPass(
        const Device* pDevice,
        const SR_UTILS_NS::Vector<VkAttachmentDescription2>& attachments,
        uint8_t sampleCount,
        VkImageAspectFlags depthAspect,
        VkFormat depthFormat
    ) {
        EVK_TRACY_ZONE;
        VK_GRAPH("Types::CreateRenderPass() : create vulkan render pass...");

        for (uint32_t i = 0; i < attachments.size(); ++i) {
            if (!Tools::IsFormatInRange(attachments[i].format)) {
                VK_HALT("Types::CreateRenderPass() : format is not in a range! Index: {}", i);
                return RenderPass();
            }
        }

        const auto attachmentsCount = static_cast<uint32_t>(attachments.size());
        const bool isMultisampled = sampleCount > 1;
        const bool hasDepth = depthAspect != Tools::Initializers::EVK_IMAGE_ASPECT_NONE && depthFormat != VK_FORMAT_UNDEFINED;

        uint32_t depthIndex = attachmentsCount;
        bool hasDepthResolve = false;
        if (hasDepth) {
            hasDepthResolve = isMultisampled && attachmentsCount >= 2 &&
                attachments[attachmentsCount - 1].format == depthFormat && attachments[attachmentsCount - 1].samples == VK_SAMPLE_COUNT_1_BIT &&
                attachments[attachmentsCount - 2].format == depthFormat;
            depthIndex = attachmentsCount - (hasDepthResolve ? 2 : 1);
        }

        SR_UTILS_NS::Vector<VkAttachmentReference2> colorReferences;
        SR_UTILS_NS::Vector<VkAttachmentReference2> resolveReferences;
        for (uint32_t i = 0; i < depthIndex; ++i) {
            const bool isResolve = isMultisampled && i % 2 == 1;
            auto&& references = isResolve ? resolveReferences : colorReferences;
            references.push_back(Details::MakeAttachmentReference(i, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL));
        }

        if (isMultisampled && colorReferences.size() != resolveReferences.size()) {
            VK_HALT("Types::CreateRenderPass() : every multisampled color attachment must have a resolve attachment!");
            return RenderPass();
        }

        const VkAttachmentReference2 depthReference = Details::MakeAttachmentReference(depthIndex, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);

        VkAttachmentReference2 depthResolveReference = {};
        VkSubpassDescriptionDepthStencilResolve depthResolve = {};
        if (hasDepthResolve) {
            depthResolveReference = Details::MakeAttachmentReference(depthIndex + 1, Tools::FindDepthFormatLayout(depthAspect, true));

            depthResolve.sType = VK_STRUCTURE_TYPE_SUBPASS_DESCRIPTION_DEPTH_STENCIL_RESOLVE;
            depthResolve.depthResolveMode = VK_RESOLVE_MODE_SAMPLE_ZERO_BIT;
            depthResolve.stencilResolveMode = VK_RESOLVE_MODE_NONE;
            depthResolve.pDepthStencilResolveAttachment = &depthResolveReference;
        }

        VkSubpassDescription2 subpass = {};
        subpass.sType = VK_STRUCTURE_TYPE_SUBPASS_DESCRIPTION_2;
        subpass.pNext = hasDepthResolve ? &depthResolve : nullptr;
        subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        subpass.colorAttachmentCount = static_cast<uint32_t>(colorReferences.size());
        subpass.pColorAttachments = colorReferences.data();
        subpass.pResolveAttachments = resolveReferences.empty() ? nullptr : resolveReferences.data();
        subpass.pDepthStencilAttachment = hasDepth ? &depthReference : nullptr;

        SR_UTILS_NS::Vector<VkSubpassDependency2> dependencies;

        if (!colorReferences.empty() || !hasDepth) {
            dependencies.push_back(Details::MakeSubpassDependency(
                VK_SUBPASS_EXTERNAL, 0,
                VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                0, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT
            ));
            dependencies.push_back(Details::MakeSubpassDependency(
                0, VK_SUBPASS_EXTERNAL,
                VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT
            ));
        }

        if (hasDepth) {
            constexpr VkPipelineStageFlags depthStages = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
            constexpr VkAccessFlags depthAccess = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

            dependencies.push_back(Details::MakeSubpassDependency(
                VK_SUBPASS_EXTERNAL, 0,
                depthStages, depthStages,
                0, depthAccess
            ));
            dependencies.push_back(Details::MakeSubpassDependency(
                0, VK_SUBPASS_EXTERNAL,
                VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                depthAccess, VK_ACCESS_SHADER_READ_BIT
            ));
        }

        VkRenderPassCreateInfo2 createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO_2;
        createInfo.attachmentCount = attachmentsCount;
        createInfo.pAttachments = attachments.data();
        createInfo.subpassCount = 1;
        createInfo.pSubpasses = &subpass;
        createInfo.dependencyCount = static_cast<uint32_t>(dependencies.size());
        createInfo.pDependencies = dependencies.data();

        auto pCreateRenderPass2 = reinterpret_cast<PFN_vkCreateRenderPass2KHR>(vkGetDeviceProcAddr(*pDevice, "vkCreateRenderPass2KHR"));
        if (!pCreateRenderPass2) {
            pCreateRenderPass2 = reinterpret_cast<PFN_vkCreateRenderPass2KHR>(vkGetDeviceProcAddr(*pDevice, "vkCreateRenderPass2"));
        }

        VkRenderPass renderPass = VK_NULL_HANDLE;
        const VkResult result = pCreateRenderPass2
            ? pCreateRenderPass2(*pDevice, &createInfo, nullptr, &renderPass)
            : Details::CreateRenderPassVersion1(*pDevice, createInfo, &renderPass);

        if (result != VK_SUCCESS) {
            VK_ERROR("Types::CreateRenderPass() : failed to create vulkan render pass! Reason: {}", Tools::Convert::result_to_description(result));
            return RenderPass();
        }

        VK_LOG("Types::CreateRenderPass() : vulkan render pass {} created successfully!", static_cast<const void*>(renderPass));

        return RenderPass { renderPass, attachmentsCount, static_cast<uint32_t>(colorReferences.size()) };
    }
}
