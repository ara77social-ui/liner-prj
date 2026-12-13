# 11. Next-Gen Upscaling, Frame Generation, FPS Boosters, Materials & Post-Processing

This specification defines the complete rendering, frame-rate amplification, automotive PBR material, and post-processing stack for **Horizon-M**, calibrated for mobile TBDR GPUs (`Mali-G615 MC6`, Immortalis, Adreno) under strict frame-time (`8.33 ms` / `16.67 ms`) and thermal budgets.

---

## 1. Upscaling & Anti-Aliasing Stack

| Technique | Target Tier | Shader / Pass | Budget (`Mali-G615`) | Notes |
| :--- | :--- | :--- | :--- | :--- |
| **Dynamic Resolution Scaling (DRS)** | All Gameplay Tiers | GPU Timestamp Feedback (`0.55x–0.90x`) | `~0.02 ms` CPU | Adjusts render viewport/scissor dynamically without recreating swapchain or G-Buffer attachments (uses `maxExtent` transient allocation). |
| **Spatial Edge-Aware Upscale (GSR / FSR1)** | `Balanced60`, `Competitive120` | Single-pass FP16 `EASU + RCAS` | `~0.40 ms` | Zero history buffer; zero ghosting on fast spinning wheels. Recommended default for 120Hz racing. |
| **Temporal Upscaling (Arm ASR / FSR2-style)** | `UltraShowcase` | Halton 2,3 Jitter + `RG16F` Motion Vectors + `YCoCg` Variance Clipping | `~1.10 ms` | Requires **Reactive Mask** (`RT2` car paint + transparents) to prevent wheel/headlight smearing. |

---

## 2. Mobile Frame Generation & Low-Latency Pipeline

Mobile devices do not expose a universal hardware optical-flow unit across Adreno/Mali. Horizon-M implements a **Shader-Based Motion-Vector Frame Generation** option (`60 FPS` rendered → `120 Hz` presented):

1. **Inputs:** `HDR_Color` (Frame `N-1` and `N`), `Depth`, and `RG16F` Screen-Space Motion Vectors (`currNDC - prevNDC`).
2. **Compute Interpolation / Extrapolation Pass:**
   - Runs as a lightweight FP16 Vulkan Compute shader (`8x8` workgroups) synthesizing `Frame N+0.5`.
   - **Disocclusion & Cut Detection:** Falls back cleanly to frame repeat on camera cuts, rapid yaw spikes, or occluded wheel wells.
3. **Mandatory HUD Separation Rule:**
   - **Never run Frame Gen on 2D UI/HUD!** Render speedometer, minimap, touch controls, and text directly into the final swapchain pass at native `120Hz` after frame synthesis so UI stays razor-sharp.
4. **Latency Guardrails:**
   - Sample touch/gyro input immediately before rendering (`Input-to-Photon` optimization).
   - Enable Frame Gen (`MotionVectorFG_60to120`) as an optional toggle in `Balanced60` / `UltraShowcase`; keep Frame Gen **OFF** in `Competitive120` (where native 120 FPS via `0.67x` + VRS + GSR gives minimum input lag).
   - Pair with Android **Swappy** / `VK_GOOGLE_display_timing` for jitter-free frame presentation.

---

## 3. Complete Frame-Rate Boosting Techniques (TBDR & Compute)

Every performance multiplier below must be implemented cleanly in the engine:

1. **160-bit/px On-Chip G-Buffer (`TRANSIENT_ATTACHMENT` + `LAZILY_ALLOCATED`):** Zero DRAM write-back for G-Buffer + Depth.
2. **Dynamic Hardware VRS (`VK_KHR_fragment_shading_rate`):**
   - Verified supported on `Mali-G615 MC6` (`Pipeline=YES`, `Attachment=YES`).
   - Speed-adaptive foveated `16x16` VRS attachment: `1x1` center & hero car, `1x2`/`2x1` mid-band, `2x2` peripheral speed blur & sky (> 120 km/h expands `2x2` ring). Saves ~25–35% fragment shading work.
3. **GPU Compute Frustum + Hi-Z Occlusion Culling (`vkCmdDrawIndexedIndirectCount`):**
   - Eliminates CPU draw-call submission bottlenecks in dense city/forest chunks.
4. **Front-to-Back Opaque Sorting:** Maximizes hardware Early-Z rejection in Subpass 0.
5. **FP16 (`mediump` / `float16_t`) ALU Discipline:** All PBR BRDFs, tonemapping, bloom, and upscaling math in FP16; `highp` strictly for world positions, depth reconstruction, and UVs.
6. **Time-Sliced Secondary Passes:**
   - Environment cubemap updates `1 face/frame` (6-frame cycle).
   - Far CSM cascade (`Cascade 2`) updates every 2nd frame.
7. **Mesh LODs (4 levels) + HLODs + Octahedral Impostors:** Distant trees/props collapse into impostor quads and batched `256m` HLOD meshes.
8. **Thermal-Proactive Scaling (`AThermalManager`):** Reads Android API 30+ thermal status and proactively trims DRS scale / VRS before the OS kernel hard-throttles clocks.

---

## 4. Automotive & World PBR Material Library

All materials pack into the canonical `ShadingModelID` (2 bits in `RT1`) + `RT2` (`Metallic`, `Wetness`, `Emissive`, `Clearcoat`):

| Material Class | `ShadingModelID` | Key Visual Features (FP16) |
| :--- | :---: | :--- |
| **Car Paint (Metallic Flake + Clearcoat)** | `1` | Dual-lobe GGX specular (broad metallic flake base + razor-sharp clearcoat top layer), micro-flake normal sparkle (`ASTC 4x4`), optional pearlescent Fresnel shift, dynamic mud/rain overlay. |
| **Wet Asphalt & Puddles** | `2` | Porosity-based albedo darkening (`0.35x` in saturated pores), procedural multi-octave puddle mask, animated raindrop ripple normals, planar/cubemap mirror reflections when `Wetness > 0.5`. |
| **Hot Brake Rotors & Exhaust Glow** | `0` | Physics-driven `brakeTemp` drives blackbody emissive (`RT2.b`) into HDR Bloom during heavy braking. |
| **Carbon Fiber & Brushed Metal** | `0` | High-frequency tiled `ASTC 4x4` weave normal map + anisotropic specular approximation. |
| **Automotive Glass & Headlights** | `Subpass 2` | Forward transparent Schlick Fresnel tint + dynamic windshield wiper rain-clear mask + additive volumetric headlight cones. |
| **Two-Sided Foliage** | `3` | Subsurface sunlight wrap/transmission + vertex shader wind wave + alpha cutout. |
| **Skidmark & Road Wear Decals** | `Subpass 0/1` | Ring-buffered decal ribbons emitted by physics wheel slip (`VehicleRenderState::wheelSlip`). |

---

## 5. AAA Mobile Post-Processing Pipeline (< 1.8 ms Total in FP16)

Executed immediately after Subpass 2 resolves `HDR_Color`:

1. **Half-Res Dual-Filter Bloom (5-mip Kawase):** Karis-weighted first downsample to prevent specular firefly flicker on car chrome and wet roads.
2. **Compute Auto-Exposure (Eye Adaptation):** 64-bin luminance histogram (`~0.1 ms`) for smooth tunnel entry/exit adaptation.
3. **Speed & Nitrous Effects:**
   - Radial peripheral velocity blur (`speedKmh > 140`) aligned with VRS `2x2` zone.
   - Subtle edge Chromatic Aberration during nitrous / high-speed boosts.
   - Thresholded horizontal anamorphic headlight streak flare.
4. **ACES Filmic / AgX-Style Tonemap + 2D Strip Color Grading LUT (`256x16`):** Per-biome / Time-of-Day color grading (Golden Sunset, Coastal Noon, Neon Rain Night).
5. **Final Composite + RCAS Sharpening + Native-Res HUD:** Ensures crisp UI over upscaled/frame-gen 3D scene.

---

## 6. Developer & Content Tooling (Engine Readiness)

To transition smoothly from Engine R&D to full Game Production:
- **Hot-Reloadable JSON Configs:** Vehicle handling (`mass`, `suspension`, `torqueCurve`, `driftSlip`), weather presets, and post-process LUT weights loaded from `/sdcard/Android/data/com.horizonm.engine/files/` without C++ recompilation.
- **In-Engine Debug Overlay:** Toggleable HUD showing per-pass `VkQueryPool` GPU timings, CPU frame time, VMA memory usage, thermal state, active `GraphicsProfile`, and `Free-Cam` inspection mode.
