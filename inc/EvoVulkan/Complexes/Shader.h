//
// Created by Nikita on 08.05.2021.
//

#ifndef EVOVULKAN_SHADER_H
#define EVOVULKAN_SHADER_H

#include <EvoVulkan/Types/Device.h>
#include <EvoVulkan/Types/RenderPass.h>

namespace EvoVulkan::Complexes {
    struct SourceShader {
        /// relative to the cache folder
        SR_UTILS_NS::String path;
        VkShaderStageFlagBits stage = VK_SHADER_STAGE_FLAG_BITS_MAX_ENUM;
    };

    struct GLSLCompiler {
        static GLSLCompiler& Instance();

        /// Compiles a file to SPIR-V, an empty result is an error. It is called from several threads at the same time
        /// with different indices. If it is not set, the external compiler is used
        SR_HTYPES_NS::Function<SR_UTILS_NS::Vector<uint32_t>(const SR_UTILS_NS::String& path, uint32_t threadIndex)> compileFunction;
        /// path to glslc
        SR_UTILS_NS::String externalCompiler;
    };

    class DLL_EVK_EXPORT Shader : public Tools::NonCopyable {
    public:
        Shader(const Types::Device* pDevice, Types::RenderPass renderPass, VkPipelineCache cache);
        ~Shader() override;

        operator VkPipeline() const { return m_pipeline; }

    public:
        bool Load(
            const SR_UTILS_NS::String& cache,
            const SR_UTILS_NS::Vector<SourceShader>& modules,
            const SR_UTILS_NS::Vector<VkDescriptorSetLayoutBinding>& descriptorLayoutBindings,
            const SR_UTILS_NS::Vector<VkPushConstantRange>& pushConstants
        );

        /// Вызывать до Compile
        bool SetVertexDescriptions(
            const SR_UTILS_NS::Vector<VkVertexInputBindingDescription>& bindings,
            const SR_UTILS_NS::Vector<VkVertexInputAttributeDescription>& attributes
        );

        /// Вызывать до Compile. Действует на первое вложение, остальные смешиваются
        /// SRC_ALPHA / ONE_MINUS_SRC_ALPHA (нужна возможность independentBlend)
        void SetBlendFactors(VkBlendFactor srcColor, VkBlendFactor dstColor, VkBlendFactor srcAlpha, VkBlendFactor dstAlpha);

        /// Вызывать до Compile. Без записи цвета вложения не меняются, даже если фрагментный шейдер их не пишет
        void SetColorWriteEnabled(bool enabled) { m_colorWriteEnabled = enabled; }

        /// Compile и CompileCompute вызываются один раз
        bool Compile(
            VkPolygonMode polygonMode,
            VkCullModeFlags cullMode,
            VkCompareOp depthCompare,
            VkBool32 blendEnable,
            VkBool32 depthWrite,
            VkBool32 depthTest,
            VkBool32 alphaCoverage,
            VkPrimitiveTopology topology,
            VkSampleCountFlagBits rasterizationSamples
        );

        bool CompileCompute();

        void Bind(VkCommandBuffer commandBuffer) const;

    public:
        EVK_NODISCARD VkDescriptorSetLayout GetDescriptorSetLayout() const noexcept { return m_descriptorSetLayout; }
        EVK_NODISCARD VkPipeline GetPipeline() const noexcept { return m_pipeline; }
        EVK_NODISCARD VkPipelineLayout GetPipelineLayout() const noexcept { return m_pipelineLayout; }
        EVK_NODISCARD const SR_UTILS_NS::Vector<VkPushConstantRange>& GetPushConstants() const noexcept { return m_pushConstants; }
        /// Unique among all shaders, unlike addresses of vulkan objects it is never reused
        EVK_NODISCARD void* GetHandle() const noexcept;

    private:
        bool BuildLayouts();
        EVK_NODISCARD VkPipelineColorBlendAttachmentState GetBlendState(uint32_t attachment, VkBool32 blendEnable) const;

    private:
        const Types::Device* m_device = nullptr;
        Types::RenderPass m_renderPass;
        /// not owned
        VkPipelineCache m_cache = VK_NULL_HANDLE;

        void* m_handle = nullptr;

        VkPipeline m_pipeline = VK_NULL_HANDLE;
        VkPipelineLayout m_pipelineLayout = VK_NULL_HANDLE;
        VkDescriptorSetLayout m_descriptorSetLayout = VK_NULL_HANDLE;

        SR_UTILS_NS::Vector<VkPipelineShaderStageCreateInfo> m_shaderStages;
        SR_UTILS_NS::Vector<VkDescriptorSetLayoutBinding> m_layoutBindings;
        SR_UTILS_NS::Vector<VkPushConstantRange> m_pushConstants;

        SR_UTILS_NS::Vector<VkVertexInputBindingDescription> m_vertexBindings;
        SR_UTILS_NS::Vector<VkVertexInputAttributeDescription> m_vertexAttributes;

        bool m_colorWriteEnabled = true;
        VkBlendFactor m_srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        VkBlendFactor m_dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        VkBlendFactor m_srcAlphaBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        VkBlendFactor m_dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;

    };
}

#endif //EVOVULKAN_SHADER_H
