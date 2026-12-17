//
// Created by Monika on 20.08.2021.
//

#include <EvoVulkan/Tools/VulkanDebug.h>

namespace EvoVulkan::Tools {
    namespace Details {
        static thread_local LogLevel s_logLevel = LogLevel::Full;
        static std::atomic<uint64_t> s_videoMemory = 0;

        static uint64_t GetVideoMemoryMegabytes() {
            return s_videoMemory.load(std::memory_order_relaxed) / 1024 / 1024;
        }
    }

    ValidationSettings& GetValidationSettings() {
        static ValidationSettings settings;
        return settings;
    }

    void SetLoggedVideoMemory(uint64_t bytes) {
        Details::s_videoMemory.store(bytes, std::memory_order_relaxed);
    }

    LogLevel GetLogLevel() {
        return Details::s_logLevel;
    }

    void SetLogLevel(LogLevel logLevel) {
        Details::s_logLevel = logLevel;
    }

    void WriteLog(LogLevel logLevel, SR_UTILS_NS::StringView message) {
        const uint64_t megabytes = Details::GetVideoMemoryMegabytes();

        switch (logLevel) {
            case LogLevel::Errors:
                SR_VULKAN_ERROR("[{} MB] {}", megabytes, message);
                break;
            case LogLevel::Warns:
                SR_WARN("[{} MB] {}", megabytes, message);
                break;
            case LogLevel::Graphical:
                SR_VULKAN_MSG("[{} MB] {}", megabytes, message);
                break;
            default:
                SR_VULKAN_LOG("[{} MB] {}", megabytes, message);
                break;
        }
    }

    bool WriteAssert(SR_UTILS_NS::StringView message) {
        if (!IsLogEnabled(LogLevel::Asserts)) {
            return true;
        }
        return SR_UTILS_NS::LogDetails::AssertFwd(SR_FORMAT("[{} MB] {}", Details::GetVideoMemoryMegabytes(), message).ToStringView());
    }
}
