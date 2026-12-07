//
// Created by Monika on 01.02.2022.
//

#ifndef EVOVULKAN_MACROS_H
#define EVOVULKAN_MACROS_H

#ifndef _SILENCE_EXPERIMENTAL_FILESYSTEM_DEPRECATION_WARNING
    #define _SILENCE_EXPERIMENTAL_FILESYSTEM_DEPRECATION_WARNING
#endif

#ifdef __MINGW32__
    #define EVK_MINGW
    #pragma GCC diagnostic ignored "-Wattributes"
#endif

#ifdef ANDROID
    #define EVK_ANDROID
#endif

#ifdef __linux__
    #define EVK_LINUX
#endif

#ifdef _MSVC_LANG
    #define EVK_MSVC
#endif

#ifdef WIN32
    #define EVK_WIN32
#endif

#if !defined(EVK_LINUX) && !defined(EVO_VULKAN_STATIC_LIBRARY)
    #if defined(EVK_EXPORTS)
        #define DLL_EVK_EXPORT __declspec(dllexport)
    #else
        #define DLL_EVK_EXPORT __declspec(dllimport)
    #endif
#else
    #define DLL_EVK_EXPORT
#endif


#define EVK_DEBUG
#define EVK_UNUSED [[maybe_unused]]
#define EVK_MAYBE_UNUSED EVK_UNUSED
#define EVK_NODISCARD [[nodiscard]]
#define EVK_FALLTHROUGH [[fallthrough]]

#ifdef __has_cpp_attribute
    #define EVK_HAS_ATTRIBUTE __has_cpp_attribute
#else
    #define EVK_HAS_ATTRIBUTE(x) (0)
#endif

#if EVK_HAS_ATTRIBUTE(likely) || defined(EVK_MSVC)
    #define EVK_LIKELY_ATTRIBUTE [[likely]]
    #define EVK_UNLIKELY_ATTRIBUTE [[unlikely]]
#else
    #define EVK_LIKELY_ATTRIBUTE
    #define EVK_UNLIKELY_ATTRIBUTE
#endif

#define EVK_INLINE inline
#define EVK_ID_INVALID -1

#define EVK_MAX(a, b) (a > b ? a : b)
#define EVK_MIN(a, b) (a < b ? a : b)
#define EVK_CLAMP(x, upper, lower) (EVK_MIN(upper, EVK_MAX(x, lower)))

#define VK_PROTOTYPES

#ifdef EVK_WIN32
    #define VK_USE_PLATFORM_WIN32_KHR
#endif

#include <vulkan/vulkan.h>

#ifdef EVK_LINUX
    #define VK_USE_PLATFORM_WAYLAND_KHR
    #include <vulkan/vulkan_wayland.h>
#endif

#ifdef EVK_ANDROID
    #include <vulkan/vulkan_android.h>
#endif

#ifdef EVK_WIN32
    #include <direct.h>
#endif

#ifdef EVK_LINUX
    #include <cstdarg>
#endif

#include <variant>
#include <string>
#include <iostream>
#include <functional>
#include <set>
#include <vector>
#include <map>
#include <algorithm>
#include <stack>
#include <mutex>
#include <sys/stat.h>
#include <fstream>
#include <array>
#include <cstring>
#include <cmath>
#include <unordered_set>
#include <unordered_map>
#include <optional>
#include <memory>
#include <utility>
#include <cstdio>
#include <future>
#include <cinttypes>
#include <sstream>
#include <iomanip>

#ifdef RGB
    #undef RGB
#endif

#ifdef MIN
    #undef MIN
#endif

#ifdef MAX
    #undef MAX
#endif

#ifdef near
    #undef near
#endif

#ifdef far
    #undef far
#endif

#endif //EVOVULKAN_MACROS_H
