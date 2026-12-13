#pragma once

#include <array>

#include <glm/glm.hpp>

#include "core/types.h"
#include "rhi_vulkan/graphics_profile.h"

namespace hm {

// Frozen cross-module data contracts for parallel agent development (Wave 0+).
// Do NOT modify these structs without Integrator coordination.

enum class ShadingModelId : u8 {
    StandardPBR   = 0,
    CarClearcoat  = 1,
    WetAsphalt    = 2,
    Foliage       = 3,
};

struct FrameInputSnapshot {
    f32 steerInput = 0.0f;          // [-1.0 = left, +1.0 = right]
    f32 throttleInput = 0.0f;       // [0.0 .. 1.0]
    f32 brakeInput = 0.0f;          // [0.0 .. 1.0]
    bool handbrake = false;
    bool cycleCamera = false;
    bool toggleRain = false;
    f32 timeOfDayOverride = -1.0f;  // < 0 uses automatic cycle
    rhi::GraphicsTier requestedTier = rhi::GraphicsTier::Balanced60;
};

struct VehicleRenderState {
    glm::mat4 chassisTransform{1.0f};
    std::array<glm::mat4, 4> wheelTransforms{
        glm::mat4{1.0f}, glm::mat4{1.0f}, glm::mat4{1.0f}, glm::mat4{1.0f}
    };
    std::array<f32, 4> wheelSlip{0.0f, 0.0f, 0.0f, 0.0f};
    f32 speedKmh = 0.0f;
    f32 rpmNormalized = 0.0f;       // [0.0 .. 1.0]
    f32 steerAngleRad = 0.0f;
    bool brakeLightsOn = false;
    bool reverseLightsOn = false;
};

struct WeatherState {
    f32 timeOfDayHours = 14.5f;     // [0.0 .. 24.0]
    f32 rainIntensity = 0.0f;       // [0.0 .. 1.0]
    f32 globalWetness = 0.0f;       // [0.0 .. 1.0]
    f32 fogDensity = 0.0015f;
    glm::vec3 sunDirection{0.4f, 0.85f, 0.3f};
    glm::vec3 sunColor{1.0f, 0.96f, 0.90f};
};

struct MeshDrawItem {
    u32 meshHandle = 0;
    u32 materialHandle = 0;
    glm::mat4 worldTransform{1.0f};
    glm::vec4 boundingSphere{0.0f, 0.0f, 0.0f, 1.0f};  // xyz = center, w = radius
    ShadingModelId shadingModel = ShadingModelId::StandardPBR;
};

}  // namespace hm
