#pragma once

#include <volk.h>

#include "core/types.h"

namespace hm::rhi {

struct DeviceCapabilities {
    char deviceName[VK_MAX_PHYSICAL_DEVICE_NAME_SIZE]{};
    const char* vendorName = "Unknown";
    u32 vendorId = 0;
    u32 driverVersion = 0;
    u32 apiVersion = 0;

    bool supportsVulkan13 = false;
    bool supportsLazyAllocation = false;
    bool isLikelyTBDR = false;
    bool supportsVRS = false;
    bool supportsPipelineVRS = false;
    bool supportsAttachmentVRS = false;
    bool supportsRayQuery = false;
    bool supportsFloat16 = false;
    bool supportsASTC_LDR = false;

    u32 maxColorAttachments = 0;
    u32 maxInputAttachments = 0;
    u32 maxPushConstantsSize = 0;
};

enum class GraphicsTier : u8 {
    CompatibilityFallback = 0,
    Balanced60            = 1,  // Default shipping preset (zero thermal throttling)
    Competitive120        = 2,  // 120Hz locked low-latency racing preset
    UltraShowcase         = 3,  // Flagship preset with temporal upscale + optional Ray Query
};

enum class UpscaleMode : u8 {
    Bilinear        = 0,
    SpatialGSR_FSR1 = 1,  // Single-pass FP16 EASU + RCAS (zero ghosting)
    TemporalArmASR  = 2,  // Halton jitter + RG16F motion vectors + reactive mask
};

enum class FrameGenMode : u8 {
    Disabled             = 0,
    MotionVector60to120  = 1,  // Compute optical-flow/MV interpolation (HUD excluded)
};

enum class ReflectionMode : u8 {
    TimeSlicedCubemap     = 0,
    CubemapPlusPlanarWet  = 1,
    HybridRayQueryHeroCar = 2,
};

struct GraphicsProfile {
    GraphicsTier tier = GraphicsTier::Balanced60;
    const char* name = "Balanced60";

    // Pacing, Present & Frame Generation
    f32 targetFps = 60.0f;
    bool preferFifoPresent = true;  // True = FIFO VSync (thermal-safe); False = MAILBOX benchmark
    FrameGenMode frameGenMode = FrameGenMode::Disabled;

    // Dynamic Resolution & Upscaling
    f32 internalResolutionScale = 0.75f;
    bool enableDynamicResolution = true;
    f32 minDynamicScale = 0.60f;
    f32 maxDynamicScale = 0.85f;
    UpscaleMode upscaleMode = UpscaleMode::SpatialGSR_FSR1;

    // TBDR & Shading Rate Optimizations
    bool useTransientGBuffer = true;
    bool useFp16Shading = true;
    bool enablePipelineVRS = false;
    bool enableAttachmentVRS = false;
    bool enableGpuOcclusionCulling = true;

    // Shadows (CSM)
    u32 csmCascadeCount = 2;
    u32 csmResolution = 1024;
    f32 csmMaxDistanceMeters = 55.0f;

    // Reflections & Ray Tracing
    ReflectionMode reflectionMode = ReflectionMode::CubemapPlusPlanarWet;
    bool enableRayQueryReflections = false;

    // Texture & Post-Processing Stack
    u32 maxAnisotropy = 4;
    bool enableBloom = true;
    bool highQualityBloom = false;
    bool enableAutoExposure = true;
    bool enableColorGradingLUT = true;
    bool enableSpeedMotionBlur = false;
    bool enableLensFlareAndRain = false;
};

constexpr GraphicsProfile MakeGraphicsProfile(GraphicsTier tier, const DeviceCapabilities& caps) {
    GraphicsProfile p{};
    p.tier = tier;
    p.useTransientGBuffer = caps.supportsLazyAllocation;
    p.useFp16Shading = caps.supportsFloat16;
    p.preferFifoPresent = true;

    switch (tier) {
        case GraphicsTier::CompatibilityFallback:
            p.name = "CompatibilityFallback";
            p.targetFps = 60.0f;
            p.frameGenMode = FrameGenMode::Disabled;
            p.internalResolutionScale = 0.65f;
            p.enableDynamicResolution = true;
            p.minDynamicScale = 0.55f;
            p.maxDynamicScale = 0.70f;
            p.upscaleMode = UpscaleMode::Bilinear;
            p.enablePipelineVRS = false;
            p.enableAttachmentVRS = false;
            p.enableGpuOcclusionCulling = false;
            p.csmCascadeCount = 1;
            p.csmResolution = 1024;
            p.csmMaxDistanceMeters = 35.0f;
            p.reflectionMode = ReflectionMode::TimeSlicedCubemap;
            p.enableRayQueryReflections = false;
            p.maxAnisotropy = 2;
            p.enableBloom = false;
            p.highQualityBloom = false;
            p.enableAutoExposure = false;
            p.enableColorGradingLUT = true;
            p.enableSpeedMotionBlur = false;
            p.enableLensFlareAndRain = false;
            break;

        case GraphicsTier::Balanced60:
            p.name = "Balanced60";
            p.targetFps = 60.0f;
            p.frameGenMode = FrameGenMode::Disabled;  // User-toggleable to MotionVector60to120
            p.internalResolutionScale = 0.75f;
            p.enableDynamicResolution = true;
            p.minDynamicScale = 0.62f;
            p.maxDynamicScale = 0.85f;
            p.upscaleMode = UpscaleMode::SpatialGSR_FSR1;
            p.enablePipelineVRS = caps.supportsPipelineVRS;
            p.enableAttachmentVRS = caps.supportsAttachmentVRS;
            p.enableGpuOcclusionCulling = true;
            p.csmCascadeCount = 2;
            p.csmResolution = 1024;
            p.csmMaxDistanceMeters = 55.0f;
            p.reflectionMode = ReflectionMode::CubemapPlusPlanarWet;
            p.enableRayQueryReflections = false;
            p.maxAnisotropy = 4;
            p.enableBloom = true;
            p.highQualityBloom = false;
            p.enableAutoExposure = true;
            p.enableColorGradingLUT = true;
            p.enableSpeedMotionBlur = true;
            p.enableLensFlareAndRain = true;
            break;

        case GraphicsTier::Competitive120:
            p.name = "Competitive120";
            p.targetFps = 120.0f;
            p.frameGenMode = FrameGenMode::Disabled;  // Native 120Hz for lowest input lag
            p.internalResolutionScale = 0.67f;
            p.enableDynamicResolution = true;
            p.minDynamicScale = 0.55f;
            p.maxDynamicScale = 0.75f;
            p.upscaleMode = UpscaleMode::SpatialGSR_FSR1;
            p.enablePipelineVRS = caps.supportsPipelineVRS;
            p.enableAttachmentVRS = caps.supportsAttachmentVRS;
            p.enableGpuOcclusionCulling = true;
            p.csmCascadeCount = 2;
            p.csmResolution = 1024;
            p.csmMaxDistanceMeters = 45.0f;
            p.reflectionMode = ReflectionMode::TimeSlicedCubemap;
            p.enableRayQueryReflections = false;
            p.maxAnisotropy = 4;
            p.enableBloom = false;
            p.highQualityBloom = false;
            p.enableAutoExposure = false;
            p.enableColorGradingLUT = true;
            p.enableSpeedMotionBlur = false;
            p.enableLensFlareAndRain = false;
            break;

        case GraphicsTier::UltraShowcase:
            p.name = "UltraShowcase";
            p.targetFps = 60.0f;
            p.frameGenMode = FrameGenMode::Disabled;  // Optional MotionVector60to120
            p.internalResolutionScale = 0.85f;
            p.enableDynamicResolution = true;
            p.minDynamicScale = 0.72f;
            p.maxDynamicScale = 0.95f;
            p.upscaleMode = UpscaleMode::TemporalArmASR;
            p.enablePipelineVRS = caps.supportsPipelineVRS;
            p.enableAttachmentVRS = caps.supportsAttachmentVRS;
            p.enableGpuOcclusionCulling = true;
            p.csmCascadeCount = 3;
            p.csmResolution = 2048;
            p.csmMaxDistanceMeters = 90.0f;
            p.reflectionMode = caps.supportsRayQuery
                                   ? ReflectionMode::HybridRayQueryHeroCar
                                   : ReflectionMode::CubemapPlusPlanarWet;
            p.enableRayQueryReflections = caps.supportsRayQuery;
            p.maxAnisotropy = 8;
            p.enableBloom = true;
            p.highQualityBloom = true;
            p.enableAutoExposure = true;
            p.enableColorGradingLUT = true;
            p.enableSpeedMotionBlur = true;
            p.enableLensFlareAndRain = true;
            break;
    }

    return p;
}

constexpr GraphicsProfile SelectOptimalGraphicsProfile(const DeviceCapabilities& caps) {
    if (!caps.supportsVulkan13 || !caps.supportsASTC_LDR || !caps.supportsFloat16) {
        return MakeGraphicsProfile(GraphicsTier::CompatibilityFallback, caps);
    }
    return MakeGraphicsProfile(GraphicsTier::Balanced60, caps);
}

}  // namespace hm::rhi
