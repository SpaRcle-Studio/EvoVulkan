//
// Created by Monika on 26.05.2022.
//

#include <EvoVulkan/Types/Instance.h>
#include <EvoVulkan/Tools/VulkanHelper.h>

namespace EvoVulkan::Types {
    namespace Details {
        static SR_UTILS_NS::String JoinNames(const SR_UTILS_NS::Vector<const char*>& names) {
            SR_UTILS_NS::String result;
            for (auto&& pName : names) {
                if (!result.empty()) {
                    result += ", ";
                }
                result += pName;
            }
            return result;
        }
    }

    Instance::~Instance() {
        if (m_instance) {
            vkDestroyInstance(m_instance, nullptr);
            m_instance = VK_NULL_HANDLE;
        }
    }

    Instance* Instance::Create(
        const SR_UTILS_NS::String& appName,
        const SR_UTILS_NS::String& engineName,
        SR_UTILS_NS::Vector<const char*> extensions,
        const SR_UTILS_NS::Vector<const char*>& layers,
        bool gpuAssistEnabled,
        bool validationLayersEnabled,
        bool validationReportEnabled
    ) {
        EVK_TRACY_ZONE;

        if (validationReportEnabled && validationLayersEnabled && layers.empty()) {
            VK_ERROR("Instance::Create() : validation layers are enabled, but the list of layers is empty!");
            return nullptr;
        }

        /// SPIR-V 1.6 (cooperative matrix в компьют-шейдерах AMD FSR 4) допустим только с Vulkan 1.3
        uint32_t loaderVersion = VK_API_VERSION_1_0;
        if (vkEnumerateInstanceVersion(&loaderVersion) != VK_SUCCESS) {
            loaderVersion = VK_API_VERSION_1_0;
        }
        const uint32_t version = loaderVersion >= VK_API_VERSION_1_3 ? VK_API_VERSION_1_3 : VK_API_VERSION_1_2;

        VkApplicationInfo applicationInfo = {};
        applicationInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
        applicationInfo.pApplicationName = appName.c_str();
        applicationInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
        applicationInfo.pEngineName = engineName.c_str();
        applicationInfo.engineVersion = 1;
        applicationInfo.apiVersion = version;

        VkInstanceCreateInfo createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
        createInfo.pApplicationInfo = &applicationInfo;

        for (auto&& extension : Tools::GetSupportedInstanceExtensions()) {
            if (strcmp(extension.extensionName, VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME) == 0) {
                extensions.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
                createInfo.flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
                break;
            }
        }

        VK_GRAPH("Instance::Create() : creating vulkan instance...\n\tApplication name: {}\n\tEngine name: {}\n\tValidation enabled: {}\n\tExtensions: {}\n\tLayers: {}",
            appName, engineName, validationLayersEnabled, Details::JoinNames(extensions), Details::JoinNames(layers));

        createInfo.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
        createInfo.ppEnabledExtensionNames = extensions.data();

        auto&& pInstance = new Instance(version);

        VkDebugUtilsMessengerCreateInfoEXT debugCreateInfo = {};
        VkValidationFeaturesEXT validationFeatures = {};

        static constexpr VkValidationFeatureEnableEXT enabledFeatures[] = {
            VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT,
            VK_VALIDATION_FEATURE_ENABLE_BEST_PRACTICES_EXT,
            VK_VALIDATION_FEATURE_ENABLE_GPU_ASSISTED_EXT,
            VK_VALIDATION_FEATURE_ENABLE_GPU_ASSISTED_RESERVE_BINDING_SLOT_EXT
        };

        if (validationReportEnabled) {
            Tools::PopulateDebugMessengerCreateInfo(debugCreateInfo);
            createInfo.pNext = &debugCreateInfo;

            if (validationLayersEnabled) {
                createInfo.enabledLayerCount = static_cast<uint32_t>(layers.size());
                createInfo.ppEnabledLayerNames = layers.data();
            }

            if (validationLayersEnabled && gpuAssistEnabled) {
                VK_LOG("Instance::Create() : GPU Assisted Validation is enabled.");

                validationFeatures.sType = VK_STRUCTURE_TYPE_VALIDATION_FEATURES_EXT;
                validationFeatures.pNext = &debugCreateInfo;
                validationFeatures.enabledValidationFeatureCount = static_cast<uint32_t>(std::size(enabledFeatures));
                validationFeatures.pEnabledValidationFeatures = enabledFeatures;

                createInfo.pNext = &validationFeatures;
                pInstance->m_validationEnabled = true;
            }
        }

        const VkResult result = vkCreateInstance(&createInfo, nullptr, &pInstance->m_instance);
        if (result != VK_SUCCESS) {
            VK_ERROR("Instance::Create() : failed create vulkan instance! Reason: {}", Tools::Convert::result_to_description(result));
            delete pInstance;
            return nullptr;
        }

        VK_GRAPH("Instance::Create() : instance is created successfully!");

        return pInstance;
    }
}
