//
// Created by Monika on 07.02.2022.
//

#ifndef EVOVULKAN_INSTANCE_H
#define EVOVULKAN_INSTANCE_H

#include <EvoVulkan/Types/Base/VulkanObject.h>

namespace EvoVulkan::Types {
    class DLL_EVK_EXPORT Instance : public IVkObject {
    private:
        explicit Instance(uint32_t version)
            : m_version(version)
        { }

    public:
        ~Instance() override;

        static Instance* Create(
            const SR_UTILS_NS::String& appName,
            const SR_UTILS_NS::String& engineName,
            SR_UTILS_NS::Vector<const char*> extensions,
            const SR_UTILS_NS::Vector<const char*>& layers,
            bool gpuAssistEnabled,
            bool validationLayersEnabled,
            bool validationReportEnabled
        );

        operator VkInstance() const { return m_instance; }

    public:
        EVK_NODISCARD uint32_t GetVersion() const { return m_version; }
        EVK_NODISCARD bool IsReady() const override { return m_instance != VK_NULL_HANDLE; }
        EVK_NODISCARD bool IsValidationEnabled() const { return m_validationEnabled; }

    private:
        VkInstance m_instance = VK_NULL_HANDLE;
        uint32_t m_version = 0;
        bool m_validationEnabled = false;

    };
}

#endif //EVOVULKAN_INSTANCE_H
