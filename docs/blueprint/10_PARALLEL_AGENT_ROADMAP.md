# 10. Parallel-Agent Development Roadmap & Module Contracts

This roadmap restructures **Horizon-M** development after Phase 1 (verified on `CPH2747` / `Mali-G615 MC6`) so **multiple AI agents can build the Engine and Game in parallel** without merge conflicts, broken builds, or guesswork.

---

## 1. Golden Rules for Conflict-Free Parallel Agents

1. **Strict Directory Ownership:** Two parallel agents MUST NEVER edit the same `.cpp`, `.h`, or `CMakeLists.txt` file in the same wave.
2. **Modular CMake Sub-Targets:** Before Wave 1 begins, Wave 0 splits the root `CMakeLists.txt` into per-module `CMakeLists.txt` files (`add_subdirectory(...)`). Each agent only edits the `CMakeLists.txt` inside its own owned folder.
3. **Immutable Interface Contracts:** Cross-module communication happens ONLY through small POD/interface headers (`engine/core/contracts.h`) frozen by the Integrator at Wave 0.
4. **Isolated Git Branches / Worktrees:**
   - Branch naming: `agent/w<wave>-<role>` (e.g., `agent/w1-rhi`, `agent/w1-renderer`, `agent/w1-assets`).
   - Only the **Integrator Agent** merges branches into `main`, resolves root integration, and verifies the GitHub Actions APK + `adb` smoke test.

---

## 2. Agent Roster & Strict File Ownership Matrix

| Agent Role | Owned Directories / Files | Primary Responsibilities |
| :--- | :--- | :--- |
| **Agent A — Core & RHI Architect** | `engine/core/*`, `engine/rhi_vulkan/*` | `VkContext`, `GraphicsProfile`, `FIFO`/Swappy pacing, 3-subpass `VkRenderPass`, VMA transient G-Buffer + DRS viewport, `VkQueryPool` GPU profiler, `JobSystem`, `FrameArena`, `AssetIO` |
| **Agent B — TBDR Renderer, Materials & PostFX** | `engine/renderer/*`, `shaders/*` | G-Buffer/Deferred/Forward pipelines, Car Clearcoat/Metallic/Brake Glow/Carbon/Wet Asphalt/Foliage materials, CSM shadows, Sky/Fog, `GSR/FSR1` & `Arm ASR` temporal upscale, `MotionVector60to120` Frame Gen, VRS & `ray_query`, Full PostFX stack (Bloom, Auto-Exposure, ACES+LUT, Motion Blur, Lens Flare) |
| **Agent C — Asset & Compression Pipeline** | `engine/assets/*`, `tools/asset_pipeline/*`, `assets/*` | `fastgltf` glTF 2.0 loader, vertex quantization (`10_10_10_2` + `FP16`), `libktx` ASTC loader, offline CC0/AI `.glb` + `.ktx2` + 2D LUT optimizer |
| **Agent D — 120Hz Vehicle Physics** | `engine/physics/*` | Jolt Physics world, 120Hz fixed-timestep thread, `VehicleConstraint` (4-wheel suspension, drift curve, brake rotor heat), lock-free `VehicleRenderState`, hot-reloadable JSON tuning |
| **Agent E — Input, Gameplay, HUD & Audio** | `engine/input/*`, `engine/audio/*`, `game/*` | Multi-touch/gamepad input router, `IGameApp`, Chase/Hood/Free cameras, live Debug/Telemetry overlay + Graphics/FrameGen menu, `miniaudio` dynamic RPM & tire-screech audio |
| **Agent F — World Streaming & Integrator** | `engine/world/*`, root `CMakeLists.txt`, `android/*`, `.github/workflows/*` | `256m×256m` async chunk streamer, GPU `DrawIndexedIndirectCount` culling, HLODs & impostors, merging agent branches, keeping CI green, `adb` device testing |

---

## 3. Shared Data Contracts (Frozen in Wave 0)

Agents code against `engine/core/contracts.h` without waiting for each other's implementations:
- `FrameInputSnapshot`: touch steering `[-1..1]`, throttle `[0..1]`, brake `[0..1]`, handbrake, camera toggle, weather toggles, `GraphicsTier`
- `VehicleRenderState`: chassis `mat4`, 4x wheel `mat4`, `wheelSlip[4]`, `speedKmh`, `rpmNormalized`, `steerAngleRad`, `brakeLightsOn`, `reverseLightsOn`
- `WeatherState`: `timeOfDayHours [0..24]`, `rainIntensity [0..1]`, `globalWetness [0..1]`, `fogDensity`, `sunDirection`, `sunColor`
- `MeshDrawItem`: `meshHandle`, `materialHandle`, `worldTransform`, `boundingSphere`, `ShadingModelId` (`StandardPBR`, `CarClearcoat`, `WetAsphalt`, `Foliage`)

---

## 4. Parallel Execution Waves (Engine Readiness → AAA Mobile Features)

### Wave 0: Modularization, `IGameApp` & Input Boundary *(Single Integrator — Prerequisite)*
- **Goal:** Make the repository conflict-free for parallel agents and establish the engine-to-game boundary.
- **Tasks:**
  1. Wire `SelectOptimalGraphicsProfile(m_caps)` (`Balanced60` + `VK_PRESENT_MODE_FIFO_KHR`) — *(Completed in Phase 1.1)*.
  2. Split root `CMakeLists.txt` into modular `add_subdirectory` targets (`horizon_core`, `horizon_rhi_vulkan`, `horizon_assets`, `horizon_renderer`, `horizon_physics`, `horizon_input`, `horizon_audio`, `horizon_world`, `horizon_game`).
  3. Define `IGameApp` lifecycle (`OnInit`, `OnFixedUpdate`, `OnUpdate`, `OnRender`, `OnInput`, `OnShutdown`) and wire `main_android.cpp` to forward touch/key events into `FrameInputSnapshot` instead of discarding them.
  4. Remove leftover unrelated root web-template files (`package.json`, `index.html`, `metadata.json`, `vite.config.ts`, `tsconfig.json`, `.env.example`).
- **Gate:** GitHub Actions APK builds green; `adb` runs at locked 60/120 FPS on `CPH2747`.

---

### Wave 1: Phase 2 — TBDR Deferred Core, Assets & Material Foundation *(3 Agents in Parallel)*
- **Agent A (`agent/w1-rhi`):** Implement `FrameArena`, `PoolAllocator`, Big.LITTLE `JobSystem`, `AssetIO`, `VkQueryPool` GPU pass timer, Descriptor/Resource pool, Dynamic Resolution (DRS) viewport controller, and 3-Subpass `VkRenderPass` (160-bit/px transient G-Buffer + `RG16F` Motion Vector attachment).
- **Agent B (`agent/w1-renderer`):** Implement `gbuffer.vert/.frag`, `deferred_lighting.vert/.frag` (FP16 PBR + Dual-Lobe Clearcoat + Metallic Flake + Carbon/Brake Glow), `forward_transparent.frag` (Glass Fresnel), and `post_composite.frag` (ACES Filmic + 2D Color Grading LUT + Spatial `GSR/FSR1` upscale).
- **Agent C (`agent/w1-assets`):** Integrate `fastgltf` + `libktx` (ASTC 4x4/6x6) into `horizon_assets`, build `tools/asset_pipeline/` offline optimizer + 2D strip LUT generator, and pack 1 CC0 sports car `.glb` + `.ktx2`.
- **Integration Gate:** Merge A + B + C → rotating PBR sports car with metallic clearcoat & point lights renders at locked 60 FPS on `Mali-G615 MC6` with zero DRAM G-Buffer bandwidth.

---

### Wave 2: Phase 3 — 120Hz Physics, Touch HUD, Audio & Full PostFX *(3 Agents in Parallel)*
- **Agent D (`agent/w2-physics`):** Integrate Jolt Physics via `FetchContent`, create dedicated 120Hz physics thread, tune Simcade `VehicleConstraint` (4-wheel suspension, drift curve, brake rotor heat), hot-reloadable JSON vehicle config, double-buffered `VehicleRenderState`.
- **Agent E (`agent/w2-game-audio`):** Implement `engine/input/` (multi-touch steering/pedals + gamepad), `game/` (Chase/Hood/Free-Cam, live GPU/FPS/Thermal debug overlay + driving HUD), and `engine/audio/` (`miniaudio` dynamic RPM + tire screech).
- **Agent B (`agent/w2-postfx-track`):** Implement Half-Res 5-Mip Kawase Bloom, Compute Auto-Exposure, Speed Radial Motion Blur, Anamorphic Headlight Lens Flare, 2/3-Cascade CSM Shadows, and Test Arena + skidmark decals.
- **Integration Gate:** Merge D + E + B → Engine is **Game-Ready**: smooth drivable car with suspension, drift, touch HUD, debug telemetry, bloom/auto-exposure, and RPM audio on `CPH2747`.

---

### Wave 3: Phase 4 — Dynamic Weather, Rain Materials & Open-World Streaming *(3 Agents in Parallel)*
- **Agent B (`agent/w3-weather`):** Implement `WeatherUBO` (`timeOfDayHours`, `rainIntensity`, `globalWetness`), Physical Sky Atmosphere + Exponential Height Fog, time-sliced reflection cubemap, and Deferred Wet Asphalt & Puddle/Rain-Ripple shader + windshield raindrop effects.
- **Agent F (`agent/w3-world`):** Implement `256m×256m` spatial chunk grid, velocity-predictive async streaming thread, GPU Compute Frustum + Hi-Z Occlusion Culling (`vkCmdDrawIndexedIndirectCount`), and HLOD + foliage impostor rendering.
- **Agent C (`agent/w3-world-assets`):** Assemble a `4km×4km` starter map (Mountain + Coast + City loops) split into `256m×256m` `.glb` + `.ktx2` chunks, HLOD meshes, and biome color grading LUTs.
- **Integration Gate:** Merge B + F + C → driving at 250+ km/h across chunk boundaries in rainy night conditions with zero frame hitches.

---

### Wave 4: Phase 5/6 — Frame Generation, Temporal Upscaling, VRS, Ray Query & Thermal Guardrails *(2 Agents in Parallel)*
- **Agent B (`agent/w4-nextgen`):** Implement **Speed-Adaptive Hardware VRS** (`VK_KHR_fragment_shading_rate`), **Temporal Upscaling (`Arm ASR / FSR2-style` + reactive mask)**, **Compute Motion-Vector Frame Generation (`MotionVector60to120`, HUD excluded)**, and optional **`VK_KHR_ray_query`** Hero Car Clearcoat reflections.
- **Agent E (`agent/w4-polish`):** Add in-game Graphics Settings menu (`Balanced60` / `Competitive120` / `UltraShowcase`, `FrameGen` toggle, `DRS` toggle), `AThermalManager` automatic thermal step-down guardrail, and Swappy / `VK_GOOGLE_display_timing` frame pacing polish.
- **Integration Gate:** Final 15-minute sustained driving benchmark on `CPH2747` (`Mali-G615 MC6`) verifying zero thermal throttling in `Balanced60`, locked `120Hz` in `Competitive120`, and clean `MotionVector60to120` / `UltraShowcase` modes.

---

## 5. Copy-Paste Brief Template for Launching Any Parallel Agent

When spawning an agent for a wave, give it this strict header in its prompt:

```text
You are working on Horizon-M (branch: agent/w<N>-<role>).
Read docs/blueprint/09_DETERMINISTIC_GRAPHICS_PROFILES.md, docs/blueprint/10_PARALLEL_AGENT_ROADMAP.md, and docs/blueprint/11_NEXTGEN_MATERIALS_UPSCALING_FRAMEGEN.md first.
OWNERSHIP RULE: You may ONLY create or edit files inside: [<OWNED_PATHS>].
Do NOT modify root CMakeLists.txt, android/, or other agents' directories.
Use engine/core/contracts.h for cross-module types.
All C++20 code must compile with -fno-exceptions -fno-rtti -Wall -Wextra -Wpedantic for arm64-v8a Android NDK 27.
All fragment/compute shaders must use mediump (FP16) for color/BRDF/postfx/upscale math and highp only for world-pos/depth/UVs.
```
