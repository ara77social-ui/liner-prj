# 08. Phased Development Roadmap (Milestones for AI Studio)

AI Studio must build the engine **strictly one phase at a time**, ensuring every phase compiles cleanly in GitHub Actions and produces a verifiable visual/functional result on Android.

## Phase 1: Project Skeleton, Vulkan 1.3 Bootstrap & CI APK
- **Deliverables:** Root `CMakeLists.txt`, Android Gradle/GameActivity wrapper (`arm64-v8a`), `.github/workflows/build-android.yml`, Vulkan 1.3 initialization (`volk` + `VMA`), Swapchain management, and an animated clear-color / test triangle rendering at 60/120 FPS.
- **Verification on Android:** APK installs and runs without crash; `logcat` prints GPU name, Vulkan API version, and supported TBDR/VRS/RT extensions.

## Phase 2: TBDR Mobile Deferred Renderer Core
- **Deliverables:** 3-Subpass Vulkan RenderPass (`G-Buffer` → `Deferred Lighting` → `Forward Transparent`) with transient attachments (`STORE_OP_DONT_CARE`), `fastgltf` mesh loader, `KTX2/ASTC` texture loader, basic PBR + Clearcoat car paint shader, and `VkPipelineCache`.
- **Verification on Android:** A rotating PBR sports car mesh renders with directional sunlight, metallic clearcoat, and multiple point lights at stable 60+ FPS.

## Phase 3: Jolt Physics Vehicle & Drivable Test Arena
- **Deliverables:** Dedicated 120Hz Jolt Physics thread, `VehicleConstraint` with 4-wheel suspension, touch/gamepad steering + throttle/brake UI overlay, dynamic chase camera, and a flat/sloped test track with ramps.
- **Verification on Android:** Smooth drivable car with visible suspension compression, body roll, and drift feel decoupled from display refresh rate.

## Phase 4: Dynamic Weather, Time-of-Day & Wet Asphalt Shader
- **Deliverables:** `WeatherUBO` controller (interactive slider/toggle for Time-of-Day, Rain, Wetness), Physical Sky Atmosphere + Exponential Height Fog, time-sliced reflection cubemap, CSM shadows (3 cascades), and puddle/rain-ripple deferred asphalt shader.
- **Verification on Android:** Transitioning from sunny noon to a rainy night dynamically darkens asphalt, forms reflective puddles mirroring car headlights/streetlamps, and maintains smooth frame times.

## Phase 5: Open-World Async Streaming & HLOD
- **Deliverables:** 256m×256m spatial chunk grid, velocity-predictive async chunk loader, GPU Instancing for roadside props/trees, and HLOD horizon rendering across a 4km×4km starter world (Mountain + Coast + City).
- **Verification on Android:** Driving across chunk boundaries at 250+ km/h with zero frame hitches.

## Phase 6: Next-Gen Graphics Features & Polish
- **Deliverables:** Runtime scalability menu (Medium / High / Ultra), Snapdragon GSR / FSR upscaling pass, Hardware VRS (`VK_KHR_fragment_shading_rate`) for high-speed peripheral shading, optional Hardware Ray-Traced reflection toggle for flagship GPUs, and `miniaudio` dynamic RPM engine sound.
