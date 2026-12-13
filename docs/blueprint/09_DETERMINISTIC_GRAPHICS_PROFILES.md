# 09. Deterministic Graphics Profiles (Zero Trial-and-Error Spec)

This document locks down the exact, mathematically bounded graphics configurations for **Horizon-M** so engine and shader agents never waste iterations guessing formats, resolution scales, present modes, or feature toggles.

---

## 1. Verified Reference Device Baseline (`CPH2747` / Phase 1 Telemetry)

Captured via `adb logcat` on **2026-12-13** using the Phase 1 APK (`arm64-v8a`, Android 16):

| Telemetry Field | Observed Hardware Value | Architectural Implication |
| :--- | :--- | :--- |
| **Device / SoC** | `CPH2747` / `mt6897` (Dimensity 8300-class) | Big.LITTLE CPU + 6-core Valhall Mali GPU |
| **GPU** | `Mali-G615 MC6` (`ARM 0x13B5`) | Tile-Based Deferred Renderer (TBDR), 16x16 / 32x32 tile bin |
| **Display** | `2712x1220` (~2.22:1), 120Hz capable | Native pixel count = `3.31M` px — must use `0.67x–0.80x` internal scale |
| **Vulkan API** | `1.3.247` (`supportsVulkan13 = true`) | Full Vulkan 1.3 core + synchronization2 + dynamic rendering |
| **Tile Memory** | `supportsLazyAllocation = true` | G-Buffer stays 100% on-chip via `TRANSIENT_ATTACHMENT` + `STORE_OP_DONT_CARE` |
| **Subpass Limits** | `MaxColorAttachments = 8`, `MaxInputAttachments = 9` | Comfortably fits 3-RT + Depth + HDR Color subpass layout |
| **ALU / Textures** | `shaderFloat16 = YES`, `ASTC_LDR = YES` | Mandatory `mediump` PBR math + native `.ktx2` ASTC compression |
| **Hardware VRS** | `Pipeline = YES`, `Attachment = YES` | Peripheral `2x2` shading rate reduces fragment cost ~25–35% at speed |
| **Hardware Ray Query** | `SUPPORTED` (`VK_KHR_ray_query`) | Reserve strictly for `UltraShowcase` hero-car reflections |
| **Phase 1 Finding** | `MAILBOX` ran at `1166–1300 FPS` (`0.81ms`) | Uncapped `MAILBOX` causes rapid thermal throttling; **must default to `FIFO`** |

---

## 2. Locked TBDR Memory & Attachment Budget (Invariant Across All Tiers)

Never alter these attachment formats per-preset; keeping one canonical G-Buffer layout eliminates shader permutation explosions and guarantees on-chip residency on Mali/Adreno:

| Attachment | Vulkan Format | Bits/px | Usage & Load/Store Ops | Contents |
| :--- | :--- | :--- | :--- | :--- |
| **RT0 (Albedo+AO)** | `VK_FORMAT_R8G8B8A8_SRGB` | 32 | `TRANSIENT \| COLOR \| INPUT`, `CLEAR` / `DONT_CARE` | `Albedo.rgb` + `AO.a` |
| **RT1 (Normal+Rough+ID)** | `VK_FORMAT_A2B10G10R10_UNORM_PACK32` | 32 | `TRANSIENT \| COLOR \| INPUT`, `CLEAR` / `DONT_CARE` | Octahedral `Normal.xy` (20b) + `Roughness` (10b) + `ShadingID` (2b) |
| **RT2 (Material+Wet)** | `VK_FORMAT_R8G8B8A8_UNORM` | 32 | `TRANSIENT \| COLOR \| INPUT`, `CLEAR` / `DONT_CARE` | `Metallic.r`, `Wetness.g`, `Emissive.b`, `Clearcoat.a` |
| **Depth/Stencil** | `VK_FORMAT_D24_UNORM_S8_UINT` (fallback `D32_SFLOAT`) | 32 | `TRANSIENT \| DEPTH_STENCIL \| INPUT`, `CLEAR` / `DONT_CARE` | Hardware depth (read as `input_attachment` in Subpass 1) |
| **HDR Scene Color** | `VK_FORMAT_B10G11R11_UFLOAT_PACK32` (fallback `R16G16B16A16_SFLOAT`) | 32 | `COLOR \| SAMPLED` (resolved to upscale/tonemap), `CLEAR` / `STORE` | Linear HDR output of Subpass 1 + Subpass 2 |

**Total On-Chip Tile Footprint:** `160 bits/pixel` (20 bytes/pixel). This stays well inside Mali-G615 and Adreno tile-buffer limits with **zero DRAM write-back** for G-Buffer + Depth.

---

## 3. Deterministic Graphics Presets (No Trial-and-Error)

### Preset A: `Balanced60` — **Default Recommended Profile (Zero Thermal Throttling)**
Designed for sustained 30+ minute open-world driving at locked 60 FPS on `Mali-G615 MC6` and mid/upper-mid Android GPUs.
- **Present Mode / Target FPS:** `VK_PRESENT_MODE_FIFO_KHR` | `60 FPS` (`16.67 ms` budget)
- **Internal Render Scale:** `0.75x` (`2034x915` on `2712x1220`, ~1.86M px — 44% fewer pixels than native)
- **Upscaling:** Spatial Edge-Aware Upscaler (**Snapdragon GSR / FSR1 EASU+RCAS** in FP16)
- **Shading Rate (VRS):** `Pipeline VRS` (`1x1` center HUD/car, `2x2` outer peripheral band when speed > 80 km/h)
- **Shadows (CSM):** `2 Cascades`, `1024x1024` (`D16_UNORM` PCF 4-tap), `55m` max shadow distance
- **Reflections:** Time-sliced `128x128` Sky/Environment Cubemap (1 face/frame) + Analytic Wet-Road Specular
- **Hardware Ray Query:** **OFF** (saves ~2.5–4.0 ms/frame and prevents thermal throttling)
- **ASTC Texture Cap / Anisotropy:** `ASTC 4x4` (hero paint/normals), `ASTC 6x6` (world), `4x` Anisotropic Filtering
- **Post-Processing:** ACES Filmic Tonemap + Half-Res Bloom (5-mip) + Subtle Vignette

### Preset B: `Competitive120` — **High-Refresh Racing Profile (120Hz Displays)**
Designed for 120Hz displays (`CPH2747` supports 120Hz) where input latency and motion clarity are top priority.
- **Present Mode / Target FPS:** `VK_PRESENT_MODE_FIFO_KHR` + `ANativeWindow_setFrameRate(120.0f)` | `120 FPS` (`8.33 ms` budget)
- **Internal Render Scale:** `0.67x` (`1817x817` on `2712x1220`, ~1.48M px — 55% fewer pixels than native)
- **Upscaling:** Spatial **GSR / FSR1** (single compute/fragment pass < 0.4ms in FP16)
- **Shading Rate (VRS):** `Pipeline + Attachment VRS` (`2x2` peripheral and sky tiles always active)
- **Shadows (CSM):** `2 Cascades`, `1024x1024` (`D16_UNORM` 1-tap/rotated 2-tap), `45m` range
- **Reflections:** Time-sliced `128x128` Cubemap (update every 2nd frame) + Analytic Wet-Road Specular
- **Hardware Ray Query:** **OFF**
- **ASTC Texture Cap / Anisotropy:** `4x` Anisotropy, mip bias `0.0`
- **Post-Processing:** Fast ACES Filmic Tonemap (bloom optional/quarter-res)

### Preset C: `UltraShowcase` — **Flagship / Ray-Query Showcase Profile**
Designed for short showcase runs, photo mode, or cooled flagship devices (`supportsRayQuery == true`, e.g., `Mali-G615 MC6` / Immortalis / Adreno 740+).
- **Present Mode / Target FPS:** `VK_PRESENT_MODE_FIFO_KHR` | `60 FPS` (or `30 FPS` Thermal Safe fallback)
- **Internal Render Scale:** `0.85x` (`2305x1037` on `2712x1220`)
- **Upscaling:** Temporal / Spatial Upscaler (FSR2-style or GSR + Sharpening)
- **Shading Rate (VRS):** `Pipeline VRS` (`1x1` hero car & road center, `2x2` sky/edges)
- **Shadows (CSM):** `3 Cascades`, `2048x2048` (`D16_UNORM` PCF), `90m` range
- **Reflections:** Sky Cubemap + **Hardware Ray-Traced Reflections (`VK_KHR_ray_query`)** strictly masked to `ShadingModelID == 1` (Hero Car Clearcoat) & `Wetness > 0.6` at half-res
- **ASTC Texture Cap / Anisotropy:** `8x` Anisotropic Filtering
- **Post-Processing:** ACES Filmic + Full 6-mip Bloom + Auto-Exposure + Subtle Speed Radial Blur

### Preset D: `CompatibilityFallback` — **Low-End / Non-VRS Vulkan 1.1–1.3 Devices**
Automatically selected if `supportsFloat16 == false` or `supportsLazyAllocation == false`.
- **Present Mode / Target FPS:** `VK_PRESENT_MODE_FIFO_KHR` | `30–60 FPS`
- **Internal Render Scale:** `0.65x` + Bilinear Upscale
- **VRS / Ray Query:** **OFF**
- **Shadows:** `1 Cascade`, `1024x1024`, `35m` range

---

## 4. Deterministic Auto-Selection & Thermal Policy

1. **Startup Selection (`engine/rhi_vulkan/graphics_profile.h`):**
   - Inspect `DeviceCapabilities`:
     - If `!caps.supportsVulkan13 || !caps.supportsASTC_LDR` → `CompatibilityFallback`
     - Else if `caps.supportsVRS && caps.supportsFloat16 && caps.supportsLazyAllocation` → **`Balanced60`** (default safe shipping preset; `Competitive120` & `UltraShowcase` selectable in-game).
2. **Present Mode Rule (Fixing Phase 1 1200+ FPS Burn):**
   - Always prefer `VK_PRESENT_MODE_FIFO_KHR` for gameplay (guaranteed tear-free VSync pacing + zero wasted frames).
   - Only enable `VK_PRESENT_MODE_MAILBOX_KHR` if the user/developer explicitly activates `BenchmarkUncapped` mode.
3. **Thermal Step-Down Guardrail (Phase 6):**
   - Monitor frame time & Android Thermal Status API (`AThermalManager_getCurrentThermalStatus`, API 30+).
   - If thermal status reaches `MODERATE`/`SEVERE`, automatically step down one tier (`UltraShowcase → Balanced60 → 0.65x scale`) instead of letting the OS kernel violently throttle clocks.
