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
| **Agent A — RHI & Core Architect** | `engine/core/*`, `engine/rhi_vulkan/*` | `VkContext`, `GraphicsProfile`, `FIFO`/120Hz frame pacing, 3-subpass `VkRenderPass`, VMA transient G-Buffer images, `JobSystem`, `FrameArena` |
| **Agent B — TBDR Renderer & Shaders** | `engine/renderer/*`, `shaders/*` | G-Buffer/Deferred/Forward pipelines, PBR + Clearcoat + Wet Asphalt, CSM shadows, Sky/Fog, GSR/FSR1 upscale, VRS & optional `ray_query` |
| **Agent C — Asset & Compression Pipeline** | `engine/assets/*`, `tools/asset_pipeline/*`, `assets/*` | `fastgltf` glTF 2.0 loader, vertex quantization (`10_10_10_2` + `FP16`), `libktx` ASTC loader, offline CC0/AI `.glb` + `.ktx2` optimizer |
| **Agent D — 120Hz Vehicle Physics** | `engine/physics/*` | Jolt Physics world, 120Hz fixed-timestep thread, `VehicleConstraint` (4-wheel suspension, Pacejka/arcade drift), lock-free `VehicleSnapshot` |
| **Agent E — Gameplay, HUD & Audio** | `game/*`, `engine/audio/*` | Chase/hood cameras, touch/gamepad steering & pedals, telemetry/scalability HUD, `miniaudio` dynamic RPM engine & tire-screech audio |
| **Agent F — World Streaming & Integrator** | `engine/world/*`, root `CMakeLists.txt`, `android/*`, `.github/workflows/*` | `256m×256m` async chunk streamer, HLODs, GPU instancing, merging agent branches, keeping CI green, `adb` device testing |

---

## 3. Shared Data Contracts (Frozen in Wave 0)

Agents code against these shared structs without waiting for each other's implementations:

```cpp
// engine/core/contracts.h (Frozen before Wave 1)
// 1. FrameInputSnapshot: touch steering [-1..1], throttle [0..1], brake [0..1], handbrake, camera toggle, GraphicsTier
// 2. VehicleRenderState: chassis mat4, 4x wheel mat4, speedKmh, rpmNormalized, steerAngle, wheelSlip[4], brakeLightsOn
// 3. WeatherState: timeOfDayHours [0..24], rainIntensity [0..1], globalWetness [0..1], fogDensity, sunDir, sunColor
// 4. MeshDrawItem: meshHandle, materialHandle, worldTransform, boundsSphere, shadingModelId (0=PBR,1=Clearcoat,2=WetAsphalt,3=Foliage)
```

---

## 4. Parallel Execution Waves (Post-Phase 1 → Phase 6)

### Wave 0: Modularization & Frame-Pacing Fix *(Single Integrator — Prerequisite)*
- **Goal:** Prepare the repo for parallel agents and lock the Phase 1 findings.
- **Tasks:**
  1. Update `VkContext` to use `SelectOptimalGraphicsProfile(m_caps)` (`Balanced60` default, `VK_PRESENT_MODE_FIFO_KHR` so gameplay doesn't burn battery at 1200 FPS, with optional `Benchmark` flag).
  2. Split root `CMakeLists.txt` into modular `add_subdirectory` targets (`horizon_core`, `horizon_rhi_vulkan`, `horizon_assets`, `horizon_renderer`, `horizon_physics`, `horizon_world`, `horizon_audio`, `horizon_game`).
  3. Create `engine/core/contracts.h` with `FrameInputSnapshot`, `VehicleRenderState`, `WeatherState`, `MeshDrawItem`.
  4. Remove leftover unrelated root web-template files (`package.json`, `index.html`, `metadata.json`, `vite.config.ts`, `tsconfig.json`, `.env.example`).
- **Gate:** GitHub Actions APK builds green; `adb` runs at locked 60/120 FPS on `CPH2747`.

---

### Wave 1: Phase 2 — TBDR Deferred Core + Asset Loader *(3 Agents in Parallel)*
- **Agent A (`agent/w1-rhi`):** Implement 3-Subpass `VkRenderPass` (G-Buffer → Deferred Lighting → Forward Transparent) using the locked 160-bit/px layout from `09_DETERMINISTIC_GRAPHICS_PROFILES.md`, transient VMA allocator (`LAZILY_ALLOCATED`), and `FrameArena`.
- **Agent B (`agent/w1-renderer`):** Implement `gbuffer.vert/.frag`, `deferred_lighting.vert/.frag` (FP16 PBR + Clearcoat BRDF), `forward_transparent.frag`, `tonemap_upscale.frag` (ACES + GSR/FSR1 spatial upscale) using mock cube/sphere test meshes.
- **Agent C (`agent/w1-assets`):** Integrate `fastgltf` + `libktx` (ASTC 4x4/6x6) into `horizon_assets`, write an offline Python/CLI pipeline in `tools/asset_pipeline/` (using `gltfpack` / `ktx`) and pack 1 CC0 sports car `.glb` + `.ktx2` textures.
- **Integration Gate:** Merge A + B + C → rotating PBR sports car with metallic clearcoat & point lights renders at locked 60 FPS on `Mali-G615 MC6` with zero DRAM G-Buffer bandwidth.

---

### Wave 2: Phase 3 — 120Hz Drivable Car + Chase Cam + Audio *(3 Agents in Parallel)*
- **Agent D (`agent/w2-physics`):** Integrate Jolt Physics via `FetchContent`, create dedicated 120Hz physics thread, tune Simcade `VehicleConstraint` (4-wheel suspension, anti-roll, drift slip curve), output double-buffered `VehicleRenderState`.
- **Agent E (`agent/w2-game-audio`):** Implement `game/` (`ChaseCamera` with speed-based FOV & spring lag, touch steering/throttle/brake/handbrake overlay, live FPS/Thermal HUD) + `engine/audio/` (`miniaudio` RPM synthesizer/blender).
- **Agent B (`agent/w2-track`):** Build a drivable Test Arena mesh/material (asphalt + curbs + ramps) and tire skidmark ribbon renderer.
- **Integration Gate:** Merge D + E + B → smooth drivable car with suspension compression, body roll, drift feel, chase camera, and RPM audio on `CPH2747`.

---

### Wave 3: Phase 4 — Dynamic Time-of-Day, Rain & Wet Asphalt *(2 Agents in Parallel)*
- **Agent B (`agent/w3-weather`):** Add `WeatherUBO` (`timeOfDayHours`, `rainIntensity`, `globalWetness`), Physical Sky Atmosphere + Exponential Height Fog, 2/3-Cascade CSM shadows, time-sliced reflection cubemap, and deferred puddle/rain-ripple wet asphalt shader.
- **Agent E (`agent/w3-weather-ui`):** Add interactive Time-of-Day & Rain toggles to `game/` HUD, dynamic car headlights/taillights, and Subpass 2 windshield/camera rain streaks + tire spray particles.
- **Integration Gate:** Merge B + E → sunny noon transitions smoothly to rainy night with reflective puddles mirroring headlights at locked 60 FPS.

---

### Wave 4: Phase 5 — Open-World 256m Streaming & HLOD *(2 Agents in Parallel)*
- **Agent F (`agent/w4-world`):** Implement `256m×256m` spatial chunk grid, velocity-predictive async streaming thread, GPU Instancing (`vkCmdDrawIndexedIndirect`) for trees/streetlamps/barriers, and HLOD horizon switching.
- **Agent C (`agent/w4-world-assets`):** Generate/assemble a `4km×4km` starter map (Mountain + Coast + City loops) split into `256m×256m` `.glb` + `.ktx2` chunks and HLOD meshes.
- **Integration Gate:** Merge F + C → driving at 250+ km/h across chunk borders produces zero frame-time spikes (`< 16.6ms` in `Balanced60`).

---

### Wave 5: Phase 6 — VRS, Ray-Query & Thermal Scalability *(2 Agents in Parallel)*
- **Agent B (`agent/w5-nextgen`):** Wire `GraphicsProfile` runtime switching (`Balanced60` / `Competitive120` / `UltraShowcase`), Hardware VRS (`VK_KHR_fragment_shading_rate`) peripheral `2x2` shading, and optional `VK_KHR_ray_query` reflections on hero car clearcoat.
- **Agent E (`agent/w5-polish`):** Add in-game Graphics Settings menu + `AThermalManager` automatic thermal step-down guardrail + Swappy / `VK_GOOGLE_display_timing` frame pacing polish.
- **Integration Gate:** Final 15-minute sustained driving test on `CPH2747` (`Mali-G615 MC6`) verifying zero thermal throttling in `Balanced60` and clean `Competitive120` / `UltraShowcase` modes.

---

## 5. Copy-Paste Brief Template for Launching Any Parallel Agent

When spawning an agent for a wave, give it this strict header in its prompt:

```text
You are working on Horizon-M (branch: agent/w<N>-<role>).
Read docs/blueprint/09_DETERMINISTIC_GRAPHICS_PROFILES.md and docs/blueprint/10_PARALLEL_AGENT_ROADMAP.md first.
OWNERSHIP RULE: You may ONLY create or edit files inside: [<OWNED_PATHS>].
Do NOT modify root CMakeLists.txt, android/, or other agents' directories.
Use engine/core/contracts.h for cross-module types.
All C++20 code must compile with -fno-exceptions -fno-rtti -Wall -Wextra -Wpedantic for arm64-v8a Android NDK 27.
All fragment shaders must use mediump (FP16) for color/BRDF math and highp only for world-pos/depth/UVs.
```
