cmake_minimum_required(VERSION 3.16)
project(EvoVulkan)

cmake_policy(SET CMP0074 NEW)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(EVO_VULKAN_BUILD_VMA "Build Vulkan Memory Allocator" ON)
if (EVO_VULKAN_BUILD_VMA)
    add_compile_definitions(EVO_VULKAN_BUILD_VMA)
endif()

message(STATUS "[SpaRcle Engine] [EvoVulkan] Vulkan SDK path: $ENV{VULKAN_SDK}")

find_package(Vulkan REQUIRED)

message(STATUS "[SpaRcle Engine] [EvoVulkan] Vulkan SDK Version: ${Vulkan_VERSION}")

add_library(EvoVulkan STATIC cxx/EvoVulkan.cxx)

if (NOT CYGWIN)
    target_link_libraries(EvoVulkan PRIVATE ${Vulkan_LIBRARY})
    target_include_directories(EvoVulkan PRIVATE ${Vulkan_INCLUDE_DIRS})
    message(STATUS "[SpaRcle Engine] [EvoVulkan] Vulkan include directories: ${Vulkan_INCLUDE_DIRS}")
endif()

# Utils brings the precompiled header, Tracy and the warning level of the engine modules.
target_link_libraries(EvoVulkan PUBLIC Utils)

if (UNIX)
    target_compile_options(EvoVulkan PRIVATE -fPIC)
endif()

target_include_directories(EvoVulkan PUBLIC inc)
target_include_directories(EvoVulkan PUBLIC libs/VulkanMemoryAllocator/include)
