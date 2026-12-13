cmake_minimum_required(VERSION 3.22.1)

project(HorizonM
    VERSION 0.1.0
    DESCRIPTION "Horizon-M Custom C++20 Vulkan 1.3 Mobile Racing Engine"
    LANGUAGES C CXX
)

# ------------------------------------------------------------------------------
# Global C++20 & Mobile ABI Guardrails
# ------------------------------------------------------------------------------
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(ANDROID AND NOT CMAKE_ANDROID_ARCH_ABI STREQUAL "arm64-v8a")
    message(FATAL_ERROR "Horizon-M targets arm64-v8a exclusively. Received: ${CMAKE_ANDROID_ARCH_ABI}")
endif()

include(FetchContent)

# ------------------------------------------------------------------------------
# Third-Party Dependencies (Pinned Tags for Reproducible CI Builds)
# ------------------------------------------------------------------------------
set(FETCHCONTENT_QUIET OFF)

# 1. Khronos Vulkan-Headers (1.3.296 — ensures full Vulkan 1.3 + VRS + RayQuery headers)
FetchContent_Declare(
    vulkan_headers
    GIT_REPOSITORY https://github.com/KhronosGroup/Vulkan-Headers.git
    GIT_TAG        vulkan-sdk-1.3.296.0
    GIT_SHALLOW    TRUE
)

# 2. volk (Meta-loader for zero-overhead Vulkan device dispatch on Android)
FetchContent_Declare(
    volk
    GIT_REPOSITORY https://github.com/zeux/volk.git
    GIT_TAG        vulkan-sdk-1.3.296.0
    GIT_SHALLOW    TRUE
)

# 3. Vulkan Memory Allocator (VMA)
FetchContent_Declare(
    vma
    GIT_REPOSITORY https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator.git
    GIT_TAG        v3.2.1
    GIT_SHALLOW    TRUE
)

# 4. GLM (Header-only math with ARM NEON SIMD)
FetchContent_Declare(
    glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG        1.0.1
    GIT_SHALLOW    TRUE
)

# 5. EnTT (Header-only Data-Oriented ECS)
FetchContent_Declare(
    entt
    GIT_REPOSITORY https://github.com/skypjack/entt.git
    GIT_TAG        v3.14.0
    GIT_SHALLOW    TRUE
)

# Populate source trees safely (idempotent across CMake re-configures)
foreach(_dep IN ITEMS vulkan_headers volk vma glm entt)
    FetchContent_GetProperties(${_dep})
    if(NOT ${_dep}_POPULATED)
        FetchContent_Populate(${_dep})
    endif()
endforeach()

# ------------------------------------------------------------------------------
# Interface Targets for Header-Only Third-Party Libraries
# ------------------------------------------------------------------------------
add_library(horizon_third_party INTERFACE)
target_include_directories(horizon_third_party SYSTEM BEFORE INTERFACE
    "${vulkan_headers_SOURCE_DIR}/include"
    "${volk_SOURCE_DIR}"
    "${vma_SOURCE_DIR}/include"
    "${glm_SOURCE_DIR}"
    "${entt_SOURCE_DIR}/src"
)
target_compile_definitions(horizon_third_party INTERFACE
    VK_NO_PROTOTYPES
    VK_USE_PLATFORM_ANDROID_KHR
    VMA_STATIC_VULKAN_FUNCTIONS=0
    VMA_DYNAMIC_VULKAN_FUNCTIONS=1
    GLM_FORCE_RADIANS
    GLM_FORCE_DEPTH_ZERO_TO_ONE
    GLM_FORCE_INTRINSICS
    GLM_FORCE_NEON
    ENTT_NOEXCEPTION
)

# ------------------------------------------------------------------------------
# Engine Core Module (Header-only in Phase 1, expanded in Phase 2+)
# ------------------------------------------------------------------------------
add_library(horizon_core INTERFACE)
target_include_directories(horizon_core INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/engine"
)
target_link_libraries(horizon_core INTERFACE
    horizon_third_party
)

# ------------------------------------------------------------------------------
# Engine Vulkan 1.3 RHI Module (-fno-exceptions, -fno-rtti)
# ------------------------------------------------------------------------------
add_library(horizon_rhi_vulkan STATIC
    "${volk_SOURCE_DIR}/volk.c"
    engine/rhi_vulkan/vma_impl.cpp
    engine/rhi_vulkan/graphics_profile.h
    engine/rhi_vulkan/vk_context.h
    engine/rhi_vulkan/vk_context.cpp
)

target_link_libraries(horizon_rhi_vulkan
    PUBLIC
        horizon_core
        horizon_third_party
)

target_compile_options(horizon_rhi_vulkan PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti -Wall -Wextra -Wpedantic>
)

# Silence pedantic warnings inside third-party single-file compilation units
set_source_files_properties(
    "${volk_SOURCE_DIR}/volk.c"
    engine/rhi_vulkan/vma_impl.cpp
    PROPERTIES COMPILE_OPTIONS "-w"
)

# ------------------------------------------------------------------------------
# Android GameActivity Native Entry Shared Library (libhorizon_engine.so)
# ------------------------------------------------------------------------------
if(ANDROID)
    find_package(game-activity REQUIRED CONFIG)

    add_library(horizon_engine SHARED
        android/app/src/main/cpp/main_android.cpp
    )

    target_compile_options(horizon_engine PRIVATE
        -fno-exceptions
        -fno-rtti
        -Wall
        -Wextra
        -Wpedantic
    )

    target_link_libraries(horizon_engine
        PRIVATE
            horizon_rhi_vulkan
            game-activity::game-activity_static
            android
            nativewindow
            log
            dl
    )

    # Ensure GameActivity JNI entry point is never stripped by --gc-sections
    target_link_options(horizon_engine PRIVATE
        "-u" "Java_com_google_androidgamesdk_GameActivity_initializeNativeCode"
    )
endif()
