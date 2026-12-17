//
// Created by Monika on 01.02.2022.
//

#ifndef EVOVULKAN_MACROS_H
#define EVOVULKAN_MACROS_H

#include <Utils/stdInclude.h>

#include <Utils/Common/AssertFwd.h>
#include <Utils/Common/NonCopyable.h>
#include <Utils/Common/ToString.h>
#include <Utils/Profile/TracyContext.h>
#include <Utils/Types/FlatHashMap.h>
#include <Utils/Types/Function.h>
#include <Utils/Types/Pair.h>
#include <Utils/Types/RawPointerHolder.h>
#include <Utils/Types/Set.h>
#include <Utils/Types/String.h>
#include <Utils/Types/Vector.h>

#include <vulkan/vulkan.h>

#ifdef SR_LINUX
    #define VK_USE_PLATFORM_WAYLAND_KHR
    #include <vulkan/vulkan_wayland.h>
#endif

#ifdef SR_ANDROID
    #include <vulkan/vulkan_android.h>
#endif

/// vulkan.h on Windows brings Windows.h with these macros
#undef RGB
#undef MIN
#undef MAX
#undef near
#undef far

#define DLL_EVK_EXPORT
#define EVK_MAYBE_UNUSED SR_MAYBE_UNUSED
#define EVK_NODISCARD SR_NODISCARD

#define EVK_MAX(a, b) ((a) > (b) ? (a) : (b))
#define EVK_MIN(a, b) ((a) < (b) ? (a) : (b))

#ifdef SR_ANDROID
    #define EVK_ANDROID
#endif

#ifdef SR_LINUX
    #define EVK_LINUX
#endif

#ifdef SR_WIN32
    #define EVK_WIN32
#endif

#endif //EVOVULKAN_MACROS_H
