//
// Created by Nikita on 08.05.2021.
//

#include <EvoVulkan/Complexes/Shader.h>
#include <EvoVulkan/Tools/VulkanTools.h>

#include <Utils/FileSystem/FileSystem.h>
#include <Utils/FileSystem/Path.h>
#include <Utils/FileSystem/VFS.h>

namespace EvoVulkan::Complexes {
    namespace Details {
        static SR_UTILS_NS::Vector<uint32_t> ReadSpirV(const SR_UTILS_NS::String& path) {
            EVK_TRACY_ZONE;

            SR_UTILS_NS::String content;
            if (!SR_UTILS_NS::FileSystem::ReadFile(path, content) || content.size() % sizeof(uint32_t) != 0) {
                VK_ERROR("Shader::ReadSpirV() : failed to read file!\n\tPath: {}", path);
                return { };
            }

            SR_UTILS_NS::Vector<uint32_t> spirV(content.size() / sizeof(uint32_t));
            memcpy(spirV.data(), content.data(), content.size());
            return spirV;
        }

        static void CompileExternally(const SR_UTILS_NS::String& inputFile, const SR_UTILS_NS::String& outputFile) {
            EVK_TRACY_ZONE;

        #if defined(EVK_WIN32) || defined(EVK_LINUX)
            SR_UTILS_NS::String command = SR_FORMAT("\"{}\" -c \"{}\" -o \"{}\"", GLSLCompiler::Instance().externalCompiler, inputFile, outputFile);
            #ifdef EVK_WIN32
                /// cmd.exe removes the outer pair of quotes
                command = SR_FORMAT("\"{}\"", command);
            #endif
            if (system(command.c_str()) != 0) {
                VK_ERROR("Shader::CompileExternally() : the compiler has returned an error!\n\tCommand: {}", command);
            }
        #else
            VK_ERROR("Shader::CompileExternally() : the platform does not support shader compilation!");
        #endif
        }

        static SR_UTILS_NS::Vector<uint32_t> LoadSpirV(const SR_UTILS_NS::String& inputFile, uint32_t threadIndex) {
            EVK_TRACY_ZONE;

            const SR_UTILS_NS::String outputFile = inputFile + ".spv";
            const SR_UTILS_NS::String hashFile = inputFile + ".spv.hash";

            auto&& vfs = SR_UTILS_NS::VFS::Instance();

            const uint64_t hash = vfs.IsFileExists(inputFile.ToStringView()) ? SR_UTILS_NS::FileSystem::GetFileHash(inputFile) : 0;
            if (hash == SR_UTILS_NS::FileSystem::ReadHashFromFile(hashFile) && vfs.IsFileExists(outputFile.ToStringView())) {
                return ReadSpirV(outputFile);
            }

            SR_UTILS_NS::Vector<uint32_t> spirV;

            if (auto&& compileFunction = GLSLCompiler::Instance().compileFunction) {
                spirV = compileFunction(inputFile, threadIndex);
                if (!spirV.empty()) {
                    SR_UTILS_NS::FileSystem::WriteToFile(
                        outputFile.ToStringView(),
                        SR_UTILS_NS::StringView(reinterpret_cast<const char*>(spirV.data()), spirV.size() * sizeof(uint32_t))
                    );
                }
            }
            else {
                /// the result of the previous compilation must not be taken for the new one
                if (vfs.IsFileExists(outputFile.ToStringView())) {
                    vfs.Delete(outputFile.ToStringView());
                }
                CompileExternally(inputFile, outputFile);
                if (vfs.IsFileExists(outputFile.ToStringView())) {
                    spirV = ReadSpirV(outputFile);
                }
            }

            if (spirV.empty()) {
                VK_ERROR("Shader::LoadSpirV() : failed to compile shader!\n\tPath: {}", inputFile);
                return { };
            }

            SR_UTILS_NS::FileSystem::WriteHashToFile(hashFile, hash);

            return spirV;
        }
    }

    GLSLCompiler& GLSLCompiler::Instance() {
        static GLSLCompiler compiler;
        return compiler;
    }

    Shader::Shader(const Types::Device* pDevice, Types::RenderPass renderPass, VkPipelineCache cache)
        : m_device(pDevice)
        , m_renderPass(renderPass)
        , m_cache(cache)
    { }

    Shader::~Shader() {
        if (m_pipeline != VK_NULL_HANDLE) {
            vkDestroyPipeline(*m_device, m_pipeline, nullptr);
        }

        if (m_pipelineLayout != VK_NULL_HANDLE) {
            vkDestroyPipelineLayout(*m_device, m_pipelineLayout, nullptr);
        }

        if (m_descriptorSetLayout != VK_NULL_HANDLE) {
            vkDestroyDescriptorSetLayout(*m_device, m_descriptorSetLayout, nullptr);
        }

        for (auto&& shaderStage : m_shaderStages) {
            vkDestroyShaderModule(*m_device, shaderStage.module, nullptr);
        }
    }

    bool Shader::Load(
        const SR_UTILS_NS::String& cache,
        const SR_UTILS_NS::Vector<SourceShader>& modules,
        const SR_UTILS_NS::Vector<VkDescriptorSetLayoutBinding>& descriptorLayoutBindings,
        const SR_UTILS_NS::Vector<VkPushConstantRange>& pushConstants
    ) {
        EVK_TRACY_ZONE;

        if (modules.empty()) {
            VK_ERROR("Shader::Load() : empty modules list!");
            return false;
        }

        m_layoutBindings = descriptorLayoutBindings;
        m_pushConstants = pushConstants;

        struct LoadedModule {
            SR_UTILS_NS::String path;
            uint32_t index = 0;
            SR_UTILS_NS::Vector<uint32_t> spirV;
        };

        SR_UTILS_NS::Vector<LoadedModule> loadedModules(modules.size());
        for (uint32_t i = 0; i < modules.size(); ++i) {
            VK_LOG("Shader::Load() : load module {}", modules[i].path);
            loadedModules[i].path = cache + "/" + modules[i].path;
            loadedModules[i].index = i;
        }

        SR_UTILS_NS::ForEach<SR_UTILS_NS::ExecutionPolicy::Par>(loadedModules.begin(), loadedModules.end(), [](LoadedModule& loadedModule) {
            loadedModule.spirV = Details::LoadSpirV(loadedModule.path, loadedModule.index);
        });

        for (auto&& loadedModule : loadedModules) {
            const VkShaderModule shaderModule = loadedModule.spirV.empty() ? VK_NULL_HANDLE : Tools::LoadShaderModule(loadedModule.spirV, *m_device);
            if (shaderModule == VK_NULL_HANDLE) {
                VK_ERROR("Shader::Load() : failed to load shader module!\n\tPath: {}", loadedModule.path);
                return false;
            }
            m_shaderStages.push_back(Tools::Initializers::PipelineShaderStageCreateInfo(shaderModule, modules[loadedModule.index].stage));
        }

        return true;
    }

    bool Shader::SetVertexDescriptions(
        const SR_UTILS_NS::Vector<VkVertexInputBindingDescription>& bindings,
        const SR_UTILS_NS::Vector<VkVertexInputAttributeDescription>& attributes
    ) {
        for (uint32_t i = 0; i < bindings.size(); ++i) {
            if (bindings[i].binding != i || bindings[i].stride == 0) {
                VK_ERROR("Shader::SetVertexDescriptions() : incorrect vertex binding!");
                return false;
            }
        }

        m_vertexBindings = bindings;
        m_vertexAttributes = attributes;

        return true;
    }

    void Shader::SetBlendFactors(VkBlendFactor srcColor, VkBlendFactor dstColor, VkBlendFactor srcAlpha, VkBlendFactor dstAlpha) {
        m_srcColorBlendFactor = srcColor;
        m_dstColorBlendFactor = dstColor;
        m_srcAlphaBlendFactor = srcAlpha;
        m_dstAlphaBlendFactor = dstAlpha;
    }

    VkPipelineColorBlendAttachmentState Shader::GetBlendState(uint32_t attachment, VkBool32 blendEnable) const {
        constexpr VkColorComponentFlags allComponents = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

        const bool isFirst = attachment == 0;

        auto blendState = Tools::Initializers::PipelineColorBlendAttachmentState(m_colorWriteEnabled ? allComponents : 0, blendEnable);
        blendState.colorBlendOp = VK_BLEND_OP_ADD;
        blendState.alphaBlendOp = VK_BLEND_OP_ADD;
        blendState.srcColorBlendFactor = isFirst ? m_srcColorBlendFactor : VK_BLEND_FACTOR_SRC_ALPHA;
        blendState.dstColorBlendFactor = isFirst ? m_dstColorBlendFactor : VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        blendState.srcAlphaBlendFactor = isFirst ? m_srcAlphaBlendFactor : VK_BLEND_FACTOR_SRC_ALPHA;
        blendState.dstAlphaBlendFactor = isFirst ? m_dstAlphaBlendFactor : VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        return blendState;
    }

    bool Shader::Compile(
        VkPolygonMode polygonMode,
        VkCullModeFlags cullMode,
        VkCompareOp depthCompare,
        VkBool32 blendEnable,
        VkBool32 depthWrite,
        VkBool32 depthTest,
        VkBool32 alphaCoverage,
        VkPrimitiveTopology topology,
        VkSampleCountFlagBits rasterizationSamples
    ) {
        EVK_TRACY_ZONE;

        if (!BuildLayouts()) {
            VK_ERROR("Shader::Compile() : failed to build layouts!");
            return false;
        }

        SR_UTILS_NS::Vector<VkPipelineColorBlendAttachmentState> blendStates;
        for (uint32_t i = 0; i < m_renderPass.m_countColorAttach; ++i) {
            blendStates.push_back(GetBlendState(i, blendEnable));
        }

        static constexpr std::array dynamicStates = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };

        const VkBool32 isAlphaCoverageEnabled = alphaCoverage && rasterizationSamples > VK_SAMPLE_COUNT_1_BIT ? VK_TRUE : VK_FALSE;

        const auto vertexInputState = Tools::Initializers::PipelineVertexInputStateCreateInfo(m_vertexBindings, m_vertexAttributes);
        const auto inputAssemblyState = Tools::Initializers::PipelineInputAssemblyStateCreateInfo(topology, 0, VK_FALSE);
        const auto rasterizationState = Tools::Initializers::PipelineRasterizationStateCreateInfo(polygonMode, cullMode, VK_FRONT_FACE_CLOCKWISE);
        const auto colorBlendState = Tools::Initializers::PipelineColorBlendStateCreateInfo(static_cast<uint32_t>(blendStates.size()), blendStates.data());
        const auto multisampleState = Tools::Initializers::PipelineMultisampleStateCreateInfo(rasterizationSamples, isAlphaCoverageEnabled);
        const auto viewportState = Tools::Initializers::PipelineViewportStateCreateInfo(1, 1);
        const auto depthStencilState = Tools::Initializers::PipelineDepthStencilStateCreateInfo(depthTest, depthWrite, depthCompare);
        const auto dynamicState = Tools::Initializers::PipelineDynamicStateCreateInfo(dynamicStates.data(), static_cast<uint32_t>(dynamicStates.size()));

        auto createInfo = Tools::Initializers::PipelineCreateInfo(m_pipelineLayout, m_renderPass);
        createInfo.pVertexInputState = &vertexInputState;
        createInfo.pInputAssemblyState = &inputAssemblyState;
        createInfo.pRasterizationState = &rasterizationState;
        createInfo.pColorBlendState = &colorBlendState;
        createInfo.pMultisampleState = &multisampleState;
        createInfo.pViewportState = &viewportState;
        createInfo.pDepthStencilState = &depthStencilState;
        createInfo.pDynamicState = &dynamicState;
        createInfo.stageCount = static_cast<uint32_t>(m_shaderStages.size());
        createInfo.pStages = m_shaderStages.data();

        VkResult result = VK_SUCCESS;
        {
            EVK_TRACY_ZONE_N("vkCreateGraphicsPipelines");
            result = vkCreateGraphicsPipelines(*m_device, m_cache, 1, &createInfo, nullptr, &m_pipeline);
        }

        if (result != VK_SUCCESS) {
            VK_ERROR("Shader::Compile() : failed to create vulkan graphics pipeline!\n\tReason: {}\n\tDescription: {}",
                Tools::Convert::result_to_string(result), Tools::Convert::result_to_description(result));
            return false;
        }

        return true;
    }

    bool Shader::CompileCompute() {
        EVK_TRACY_ZONE;

        if (m_shaderStages.size() != 1 || m_shaderStages.front().stage != VK_SHADER_STAGE_COMPUTE_BIT) {
            VK_ERROR("Shader::CompileCompute() : shader stages must contain only one compute shader stage!");
            return false;
        }

        if (!BuildLayouts()) {
            VK_ERROR("Shader::CompileCompute() : failed to build layouts!");
            return false;
        }

        VkComputePipelineCreateInfo createInfo = Tools::Initializers::ComputePipelineCreateInfo(m_pipelineLayout);
        createInfo.stage = m_shaderStages.front();

        const VkResult result = vkCreateComputePipelines(*m_device, m_cache, 1, &createInfo, nullptr, &m_pipeline);
        if (result != VK_SUCCESS) {
            VK_ERROR("Shader::CompileCompute() : failed to create vulkan compute pipeline! Reason: {}", Tools::Convert::result_to_description(result));
            return false;
        }

        return true;
    }

    bool Shader::BuildLayouts() {
        EVK_TRACY_ZONE;

        if (m_pipelineLayout != VK_NULL_HANDLE) {
            VK_HALT("Shader::BuildLayouts() : shader is already compiled!");
            return false;
        }

        static std::atomic<uint64_t> handleCounter = 0;
        m_handle = reinterpret_cast<void*>(static_cast<uintptr_t>(++handleCounter));

        m_descriptorSetLayout = Tools::CreateDescriptorLayout(*m_device, m_layoutBindings);
        if (m_descriptorSetLayout == VK_NULL_HANDLE) {
            VK_ERROR("Shader::BuildLayouts() : failed to create descriptor layout!");
            return false;
        }

        m_pipelineLayout = Tools::CreatePipelineLayout(*m_device, 1, m_descriptorSetLayout, m_pushConstants);
        if (m_pipelineLayout == VK_NULL_HANDLE) {
            VK_ERROR("Shader::BuildLayouts() : failed to create pipeline layout!");
            return false;
        }

        return true;
    }

    void Shader::Bind(VkCommandBuffer commandBuffer) const {
        if (!m_pipeline || m_shaderStages.empty()) {
            return;
        }

        const bool isCompute = m_shaderStages.front().stage == VK_SHADER_STAGE_COMPUTE_BIT;
        vkCmdBindPipeline(commandBuffer, isCompute ? VK_PIPELINE_BIND_POINT_COMPUTE : VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipeline);
    }

    void* Shader::GetHandle() const noexcept {
        VK_ASSERT(m_handle);
        return m_handle;
    }
}
