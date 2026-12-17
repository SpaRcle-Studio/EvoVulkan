//
// Created by Nikita on 14.04.2021.
//

#ifndef EVOVULKAN_VULKANDEBUG_H
#define EVOVULKAN_VULKANDEBUG_H

#include <EvoVulkan/macros.h>

namespace EvoVulkan::Tools {
    enum class LogLevel : uint8_t {
        None = 0,
        Errors = 1 << 0,
        Logs = 1 << 1,
        Warns = 1 << 2,
        Graphical = 1 << 3,
        Asserts = 1 << 4,

        ErrorsOnly = Errors | Warns | Asserts,

        Full = Errors | Logs | Warns | Graphical | Asserts
    };

    struct ValidationSettings {
        bool errorAsAssert = false;
        bool muteSmallMemoryAllocations = false;
    };

    ValidationSettings& GetValidationSettings();

    /// Written at the beginning of every message
    void SetLoggedVideoMemory(uint64_t bytes);

    /// Levels are set for the current thread
    LogLevel GetLogLevel();
    void SetLogLevel(LogLevel logLevel);

    void WriteLog(LogLevel logLevel, SR_UTILS_NS::StringView message);
    bool WriteAssert(SR_UTILS_NS::StringView message);

    inline bool IsLogEnabled(LogLevel logLevel) {
        return (static_cast<uint8_t>(GetLogLevel()) & static_cast<uint8_t>(logLevel)) != 0;
    }

    /// Changes the log level of the current thread until the end of the scope
    class ScopedLogLevel : public SR_UTILS_NS::NonCopyable {
    public:
        explicit ScopedLogLevel(LogLevel logLevel)
            : m_previous(GetLogLevel())
        {
            SetLogLevel(logLevel);
        }

        ~ScopedLogLevel() override {
            SetLogLevel(m_previous);
        }

    private:
        LogLevel m_previous = LogLevel::Full;

    };

    namespace Details {
        /// A message without arguments is not a format string: it may contain braces
        inline SR_UTILS_NS::String MakeMessage(SR_UTILS_NS::String message) {
            return message;
        }

        template<typename... Args> SR_UTILS_NS::String MakeMessage(const char* pFormat, Args&&... args) requires (sizeof...(Args) > 0) {
            return SR_UTILS_NS::Format(pFormat, std::forward<Args>(args)...);
        }
    }
}

#define EVK_MESSAGE(...) EvoVulkan::Tools::Details::MakeMessage(__VA_ARGS__)

/// Arguments are not evaluated if the level is disabled
#define EVK_WRITE_LOG(logLevel, ...) (EvoVulkan::Tools::IsLogEnabled(logLevel) \
    ? EvoVulkan::Tools::WriteLog(logLevel, EVK_MESSAGE(__VA_ARGS__).ToStringView()) \
    : (void)0)

#define VK_LOG(...)   EVK_WRITE_LOG(EvoVulkan::Tools::LogLevel::Logs, __VA_ARGS__)
#define VK_INFO(...)  EVK_WRITE_LOG(EvoVulkan::Tools::LogLevel::Logs, __VA_ARGS__)
#define VK_WARN(...)  EVK_WRITE_LOG(EvoVulkan::Tools::LogLevel::Warns, __VA_ARGS__)
#define VK_ERROR(...) EVK_WRITE_LOG(EvoVulkan::Tools::LogLevel::Errors, __VA_ARGS__)
#define VK_GRAPH(...) EVK_WRITE_LOG(EvoVulkan::Tools::LogLevel::Graphical, __VA_ARGS__)

#define VK_ASSERT2(expr, ...) (!!(expr) || EvoVulkan::Tools::WriteAssert(SR_MAKE_ASSERT_MSG(EVK_MESSAGE(__VA_ARGS__)).ToStringView()))
#define VK_ASSERT(expr) VK_ASSERT2(expr, "An exception has been occured.")
#define VK_HALT(...) VK_ASSERT2(false, __VA_ARGS__)

#endif //EVOVULKAN_VULKANDEBUG_H
