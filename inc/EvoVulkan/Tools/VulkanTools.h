//
// Created by Nikita on 12.04.2021.
//

#ifndef EVOVULKAN_VULKANTOOLS_H
#define EVOVULKAN_VULKANTOOLS_H

#include <EvoVulkan/Types/Device.h>
#include <EvoVulkan/Types/Surface.h>
#include <EvoVulkan/Types/CmdPool.h>
#include <EvoVulkan/Types/CmdBuffer.h>
#include <EvoVulkan/Types/Swapchain.h>
#include <EvoVulkan/Types/Instance.h>

#include <EvoVulkan/Tools/VulkanInitializers.h>
#include <EvoVulkan/Tools/VulkanHelper.h>
#include <EvoVulkan/Tools/VulkanConverter.h>

#include <EvoVulkan/Profile.h>

namespace EvoVulkan::Tools {
    VkShaderModule LoadShaderModule(const SR_UTILS_NS::Vector<uint32_t>& spirV, VkDevice device);

    VkPipelineLayout CreatePipelineLayout(const VkDevice& device, uint32_t setLayoutCount, VkDescriptorSetLayout descriptorSetLayout, const SR_UTILS_NS::Vector<VkPushConstantRange>& pushConstants);
    VkDescriptorSetLayout CreateDescriptorLayout(const VkDevice& device, const SR_UTILS_NS::Vector<VkDescriptorSetLayoutBinding>& setLayoutBindings);

    VkPipelineCache CreatePipelineCache(const VkDevice& device);
    void DestroyPipelineCache(const VkDevice& device, VkPipelineCache* pCache);

    /// Size of one channel in bytes, for packed formats - of the whole texel
    uint8_t GetPixelTypeSize(VkFormat format);
    uint8_t GetPixelChannelsCount(VkFormat format);
    bool IsBlockCompressedFormat(VkFormat format);
    /// Depth and stencil aspects contained in the depth format
    VkImageAspectFlags GetDepthFormatAspect(VkFormat format);

    /// Count of levels in the full mip chain
    uint32_t GetMaxMipLevels(uint32_t size);

    VkCommandBuffer AllocateCommandBuffer(const VkDevice& device, VkCommandBufferAllocateInfo allocInfo);
    void FreeCommandBuffer(const VkDevice& device, const VkCommandPool& cmdPool, VkCommandBuffer* pCommandBuffer);

    VkFence CreateVulkanFence(const VkDevice& device, VkFenceCreateFlags flags);
    void DestroyVulkanFence(const VkDevice& device, VkFence* pFence);

    VkSemaphore CreateVulkanSemaphore(const VkDevice& device);
    void DestroyVulkanSemaphore(const VkDevice& device, VkSemaphore* pSemaphore);

    VkDebugUtilsMessengerEXT SetupDebugMessenger(const VkInstance& instance);

    VkDevice CreateLogicalDevice(
        VkPhysicalDevice physicalDevice,
        const Types::FamilyQueues* pQueues,
        const SR_UTILS_NS::Vector<const char*>& extensions,
        const SR_UTILS_NS::Vector<const char*>& validationLayers,
        bool dynamicRendering,
        bool shaderViewportIndexLayerSupported,
        bool deviceFaultSupported
    );

    /// Compressed images and prepared mip chains end in SHADER_READ_ONLY_OPTIMAL, other images stay in TRANSFER_DST_OPTIMAL
    bool CopyBufferToImage(
        VkCommandBuffer commandBuffer,
        VkBuffer buffer,
        VkDeviceSize bufferOffset,
        VkImage image,
        uint32_t width,
        uint32_t height,
        uint32_t mips,
        VkFormat format,
        bool preparedMipChain
    );

    VkSampler CreateSampler(
        const Types::Device* pDevice,
        uint32_t mipLevels,
        VkFilter minFilter,
        VkFilter magFilter,
        VkSamplerAddressMode addressMode,
        VkCompareOp compareOp
    );

    VkImageLayout FindDepthFormatLayout(VkImageAspectFlags aspectMask, bool readOnly);

    bool TransitionImageLayoutEx(
        VkCommandBuffer commandBuffer,
        VkImage image,
        VkImageLayout oldLayout,
        VkImageLayout newLayout,
        uint32_t mipLevels,
        VkImageAspectFlags aspectMask,
        uint32_t layerCount
    );
}

#endif //EVOVULKAN_VULKANTOOLS_H
