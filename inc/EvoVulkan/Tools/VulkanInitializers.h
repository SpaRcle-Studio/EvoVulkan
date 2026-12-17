//
// Created by Nikita on 03.05.2021.
//

#ifndef EVOVULKAN_VULKANINITIALIZERS_H
#define EVOVULKAN_VULKANINITIALIZERS_H

#include <EvoVulkan/Tools/VulkanDebug.h>
#include <EvoVulkan/Profile.h>

namespace EvoVulkan::Tools::Initializers {
    static constexpr VkImageAspectFlags EVK_IMAGE_ASPECT_NONE = VK_IMAGE_ASPECT_NONE_KHR;

    EVK_MAYBE_UNUSED static VkViewport Viewport(float_t width, float_t height, float_t minDepth, float_t maxDepth) {
        VkViewport viewport = {};
        viewport.width = width;
        viewport.height = height;
        viewport.minDepth = minDepth;
        viewport.maxDepth = maxDepth;
        return viewport;
    }

    EVK_MAYBE_UNUSED static VkRect2D Rect2D(int32_t offsetX, int32_t offsetY, uint32_t width, uint32_t height) {
        VkRect2D rect = {};
        rect.offset = { offsetX, offsetY };
        rect.extent = { width, height };
        return rect;
    }

    EVK_MAYBE_UNUSED static VkBufferCreateInfo BufferCreateInfo(VkBufferUsageFlags usage, VkDeviceSize size) {
        VkBufferCreateInfo createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        createInfo.usage = usage;
        createInfo.size = size;
        return createInfo;
    }

    EVK_MAYBE_UNUSED static VkImageCreateInfo ImageCreateInfo() {
        VkImageCreateInfo createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
        return createInfo;
    }

    EVK_MAYBE_UNUSED static VkImageViewCreateInfo ImageViewCreateInfo() {
        VkImageViewCreateInfo createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        return createInfo;
    }

    EVK_MAYBE_UNUSED static VkSamplerCreateInfo SamplerCreateInfo() {
        VkSamplerCreateInfo createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        createInfo.maxAnisotropy = 1.0f;
        return createInfo;
    }

    EVK_MAYBE_UNUSED static VkSemaphoreCreateInfo SemaphoreCreateInfo() {
        VkSemaphoreCreateInfo createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        return createInfo;
    }

    EVK_MAYBE_UNUSED static VkFenceCreateInfo FenceCreateInfo(VkFenceCreateFlags flags) {
        VkFenceCreateInfo createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        createInfo.flags = flags;
        return createInfo;
    }

    EVK_MAYBE_UNUSED static VkSubmitInfo SubmitInfo() {
        VkSubmitInfo submitInfo = {};
        submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        return submitInfo;
    }

    EVK_MAYBE_UNUSED static VkCommandBufferBeginInfo CommandBufferBeginInfo() {
        VkCommandBufferBeginInfo beginInfo = {};
        beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        return beginInfo;
    }

    EVK_MAYBE_UNUSED static VkCommandBufferAllocateInfo CommandBufferAllocateInfo(VkCommandPool commandPool, VkCommandBufferLevel level, uint32_t bufferCount) {
        VkCommandBufferAllocateInfo allocateInfo = {};
        allocateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        allocateInfo.commandPool = commandPool;
        allocateInfo.level = level;
        allocateInfo.commandBufferCount = bufferCount;
        return allocateInfo;
    }

    EVK_MAYBE_UNUSED static VkWriteDescriptorSet WriteDescriptorSet(
        VkDescriptorSet descriptorSet,
        VkDescriptorType type,
        uint32_t binding,
        const VkDescriptorImageInfo* pImageInfo,
        uint32_t descriptorCount = 1
    ) {
        VkWriteDescriptorSet writeDescriptorSet = {};
        writeDescriptorSet.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writeDescriptorSet.dstSet = descriptorSet;
        writeDescriptorSet.descriptorType = type;
        writeDescriptorSet.dstBinding = binding;
        writeDescriptorSet.pImageInfo = pImageInfo;
        writeDescriptorSet.descriptorCount = descriptorCount;
        return writeDescriptorSet;
    }

    EVK_MAYBE_UNUSED static VkWriteDescriptorSet WriteDescriptorSet(
        VkDescriptorSet descriptorSet,
        VkDescriptorType type,
        uint32_t binding,
        const VkDescriptorBufferInfo* pBufferInfo,
        uint32_t descriptorCount = 1
    ) {
        VK_ASSERT(binding != UINT32_MAX);

        if (pBufferInfo->buffer == VK_NULL_HANDLE) {
            VK_WARN("Initializers::WriteDescriptorSet() : buffer is null!");
        }

        VkWriteDescriptorSet writeDescriptorSet = {};
        writeDescriptorSet.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writeDescriptorSet.dstSet = descriptorSet;
        writeDescriptorSet.descriptorType = type;
        writeDescriptorSet.dstBinding = binding;
        writeDescriptorSet.pBufferInfo = pBufferInfo;
        writeDescriptorSet.descriptorCount = descriptorCount;
        return writeDescriptorSet;
    }

    EVK_MAYBE_UNUSED static VkDescriptorPoolCreateInfo DescriptorPoolCreateInfo(uint32_t poolSizeCount, const VkDescriptorPoolSize* pPoolSizes, uint32_t maxSets) {
        VkDescriptorPoolCreateInfo createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        createInfo.poolSizeCount = poolSizeCount;
        createInfo.pPoolSizes = pPoolSizes;
        createInfo.maxSets = maxSets;
        return createInfo;
    }

    EVK_MAYBE_UNUSED static VkDescriptorSetAllocateInfo DescriptorSetAllocateInfo(VkDescriptorPool descriptorPool, const VkDescriptorSetLayout* pSetLayouts, uint32_t descriptorSetCount) {
        VkDescriptorSetAllocateInfo allocateInfo = {};
        allocateInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        allocateInfo.descriptorPool = descriptorPool;
        allocateInfo.pSetLayouts = pSetLayouts;
        allocateInfo.descriptorSetCount = descriptorSetCount;
        return allocateInfo;
    }

    EVK_MAYBE_UNUSED static VkDescriptorSetLayoutBinding DescriptorSetLayoutBinding(VkDescriptorType type, VkShaderStageFlags stageFlags, uint32_t binding) {
        VkDescriptorSetLayoutBinding layoutBinding = {};
        layoutBinding.descriptorType = type;
        layoutBinding.stageFlags = stageFlags;
        layoutBinding.binding = binding;
        layoutBinding.descriptorCount = 1;
        return layoutBinding;
    }

    EVK_MAYBE_UNUSED static VkDescriptorSetLayoutCreateInfo DescriptorSetLayoutCreateInfo(const VkDescriptorSetLayoutBinding* pBindings, uint32_t bindingCount) {
        VkDescriptorSetLayoutCreateInfo createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        createInfo.pBindings = pBindings;
        createInfo.bindingCount = bindingCount;
        return createInfo;
    }

    EVK_MAYBE_UNUSED static VkPipelineLayoutCreateInfo PipelineLayoutCreateInfo(
        const VkDescriptorSetLayout* pSetLayouts,
        uint32_t setLayoutCount,
        const SR_UTILS_NS::Vector<VkPushConstantRange>& pushConstants
    ) {
        VkPipelineLayoutCreateInfo createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        createInfo.setLayoutCount = setLayoutCount;
        createInfo.pSetLayouts = pSetLayouts;
        createInfo.pPushConstantRanges = pushConstants.data();
        createInfo.pushConstantRangeCount = static_cast<uint32_t>(pushConstants.size());
        return createInfo;
    }

    EVK_MAYBE_UNUSED static VkPipelineShaderStageCreateInfo PipelineShaderStageCreateInfo(VkShaderModule shaderModule, VkShaderStageFlagBits stage) {
        VkPipelineShaderStageCreateInfo createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        createInfo.stage = stage;
        createInfo.module = shaderModule;
        createInfo.pName = "main";
        return createInfo;
    }

    EVK_MAYBE_UNUSED static VkPipelineVertexInputStateCreateInfo PipelineVertexInputStateCreateInfo(
        const SR_UTILS_NS::Vector<VkVertexInputBindingDescription>& bindings,
        const SR_UTILS_NS::Vector<VkVertexInputAttributeDescription>& attributes
    ) {
        VkPipelineVertexInputStateCreateInfo createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
        createInfo.vertexBindingDescriptionCount = static_cast<uint32_t>(bindings.size());
        createInfo.pVertexBindingDescriptions = bindings.data();
        createInfo.vertexAttributeDescriptionCount = static_cast<uint32_t>(attributes.size());
        createInfo.pVertexAttributeDescriptions = attributes.data();
        return createInfo;
    }

    EVK_MAYBE_UNUSED static VkPipelineInputAssemblyStateCreateInfo PipelineInputAssemblyStateCreateInfo(
        VkPrimitiveTopology topology,
        VkPipelineInputAssemblyStateCreateFlags flags,
        VkBool32 primitiveRestartEnable
    ) {
        VkPipelineInputAssemblyStateCreateInfo createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
        createInfo.topology = topology;
        createInfo.flags = flags;
        createInfo.primitiveRestartEnable = primitiveRestartEnable;
        return createInfo;
    }

    EVK_MAYBE_UNUSED static VkPipelineRasterizationStateCreateInfo PipelineRasterizationStateCreateInfo(VkPolygonMode polygonMode, VkCullModeFlags cullMode, VkFrontFace frontFace) {
        VkPipelineRasterizationStateCreateInfo createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        createInfo.polygonMode = polygonMode;
        createInfo.cullMode = cullMode;
        createInfo.frontFace = frontFace;
        createInfo.lineWidth = 1.0f;
        return createInfo;
    }

    EVK_MAYBE_UNUSED static VkPipelineColorBlendAttachmentState PipelineColorBlendAttachmentState(VkColorComponentFlags colorWriteMask, VkBool32 blendEnable) {
        VkPipelineColorBlendAttachmentState attachmentState = {};
        attachmentState.colorWriteMask = colorWriteMask;
        attachmentState.blendEnable = blendEnable;
        return attachmentState;
    }

    EVK_MAYBE_UNUSED static VkPipelineColorBlendStateCreateInfo PipelineColorBlendStateCreateInfo(uint32_t attachmentCount, const VkPipelineColorBlendAttachmentState* pAttachments) {
        VkPipelineColorBlendStateCreateInfo createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        createInfo.attachmentCount = attachmentCount;
        createInfo.pAttachments = pAttachments;
        return createInfo;
    }

    EVK_MAYBE_UNUSED static VkPipelineDepthStencilStateCreateInfo PipelineDepthStencilStateCreateInfo(VkBool32 depthTestEnable, VkBool32 depthWriteEnable, VkCompareOp depthCompareOp) {
        VkPipelineDepthStencilStateCreateInfo createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
        createInfo.depthTestEnable = depthTestEnable;
        createInfo.depthWriteEnable = depthWriteEnable;
        createInfo.depthCompareOp = depthCompareOp;
        createInfo.back.compareOp = VK_COMPARE_OP_ALWAYS;
        return createInfo;
    }

    EVK_MAYBE_UNUSED static VkPipelineViewportStateCreateInfo PipelineViewportStateCreateInfo(uint32_t viewportCount, uint32_t scissorCount) {
        VkPipelineViewportStateCreateInfo createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
        createInfo.viewportCount = viewportCount;
        createInfo.scissorCount = scissorCount;
        return createInfo;
    }

    EVK_MAYBE_UNUSED static VkPipelineMultisampleStateCreateInfo PipelineMultisampleStateCreateInfo(VkSampleCountFlagBits rasterizationSamples, VkBool32 alphaToCoverageEnable) {
        VkPipelineMultisampleStateCreateInfo createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
        createInfo.rasterizationSamples = rasterizationSamples;
        createInfo.alphaToCoverageEnable = alphaToCoverageEnable;
        createInfo.minSampleShading = 1.0f;
        return createInfo;
    }

    EVK_MAYBE_UNUSED static VkPipelineDynamicStateCreateInfo PipelineDynamicStateCreateInfo(const VkDynamicState* pDynamicStates, uint32_t dynamicStateCount) {
        VkPipelineDynamicStateCreateInfo createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
        createInfo.pDynamicStates = pDynamicStates;
        createInfo.dynamicStateCount = dynamicStateCount;
        return createInfo;
    }

    EVK_MAYBE_UNUSED static VkGraphicsPipelineCreateInfo PipelineCreateInfo(VkPipelineLayout layout, VkRenderPass renderPass) {
        VkGraphicsPipelineCreateInfo createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        createInfo.layout = layout;
        createInfo.renderPass = renderPass;
        createInfo.basePipelineIndex = -1;
        return createInfo;
    }

    EVK_MAYBE_UNUSED static VkComputePipelineCreateInfo ComputePipelineCreateInfo(VkPipelineLayout layout) {
        VkComputePipelineCreateInfo createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
        createInfo.layout = layout;
        createInfo.basePipelineIndex = -1;
        return createInfo;
    }
}

#endif //EVOVULKAN_VULKANINITIALIZERS_H
