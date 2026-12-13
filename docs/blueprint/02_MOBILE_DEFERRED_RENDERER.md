# 02. Vulkan 1.3 Mobile Deferred Renderer (TBDR Architecture)

## 1. Why TBDR-Aware Deferred Rendering?
Traditional desktop deferred rendering writes massive G-Buffers to main DRAM and reads them back, which destroys mobile memory bandwidth and causes rapid thermal throttling.
On mobile GPUs (Adreno, Mali/Immortalis), we exploit **Tile-Based Deferred Rendering (TBDR)** using **Vulkan Subpasses** so G-Buffer attachments live **exclusively inside ultra-fast on-chip Tile Memory** and are never written to system RAM.

## 2. Vulkan RenderPass & Subpass Design
Configure a single primary `VkRenderPass` for the main 3D scene with 3 subpasses:

### Subpass 0: G-Buffer Geometry Pass
- **Targets (Transient Attachments):**
  - All G-Buffer images MUST be created with `VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT | VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT` and backed by `VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT` (when supported by device).
  - `storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE` for all G-Buffer attachments (prevents DRAM write-back!).
- **Compact 128-bit/pixel G-Buffer Budget:**
  - `RT0 (RGBA8_SRGB)` [32-bit]: `Albedo.rgb` + `AmbientOcclusion.a`
  - `RT1 (RGB10A2_UNORM)` [32-bit]: Octahedral-encoded `WorldNormal.xy` (10-bit each) + `Roughness` (10-bit) + `ShadingModelID` (2-bit: 0=Standard PBR, 1=Car Clearcoat, 2=Wet Asphalt, 3=Foliage)
  - `RT2 (RGBA8_UNORM)` [32-bit]: `Metallic.r` + `WetnessMask.g` + `EmissiveIntensity.b` + `ClearcoatStrength.a`
  - `Depth (D24_UNORM_S8_UINT or D32_SFLOAT)` [32-bit]: Hardware depth buffer (also used as input attachment in Subpass 1).

### Subpass 1: Deferred Lighting Pass
- **Input Attachments:** Reads `RT0`, `RT1`, `RT2`, and `Depth` directly from on-chip tile memory via GLSL `subpassLoad()`.
- **Lighting Evaluated:**
  - Directional Sun/Moon light with Cascaded Shadow Maps (CSM).
  - SkyLight IBL (diffuse irradiance + specular pre-filtered cubemap).
  - Clustered/Tiled Point & Spot Lights (car headlights, brake lights, streetlamps, city neon in night rain).
  - Analytic wet-surface specular boost based on `Global_Wetness` and `RT2.g`.
- **Output:** `HDR_Color (R11G11B10_UFLOAT or RGBA16_SFLOAT)` — 32-bit `R11G11B10` saves 50% bandwidth over `RGBA16F` when alpha is unneeded.

### Subpass 2: Forward Transparent, Glass & Particles Pass
- Renders car windshields, headlight lenses, tire smoke, rain streaks, and HUD-world overlays directly into `HDR_Color` using the existing Depth buffer (read-only).

## 3. Shader Optimization Rules (Mobile GPU)
- **FP16 (`mediump` / `float16_t`):** Use 16-bit floating-point arithmetic for colors, normals, roughness, PBR BRDF terms, and fog. Mobile ALUs execute FP16 up to ~2x faster with lower power draw. Reserve `highp` (`fp32`) strictly for World Position, Depth reconstruction, and UV coordinates.
- **No Runtime Shader Compilation Stutter:** Pre-compile all GLSL to SPIR-V in CI and persist a `VkPipelineCache` on disk. Pre-warm all PSOs (Pipeline State Objects) on the loading screen.
- **Decals (Skidmarks & Road Wear):** Apply tire skidmarks as lightweight deferred decals inside Subpass 0/1 or mesh ribbons to preserve crisp road detail.

## 4. Upgradable Hardware Feature Tiers (Scalability)
Design the renderer with runtime-toggleable feature flags so it scales from mid-range phones to future flagship SoCs:
| Feature | Medium Tier (Mid-Range) | High Tier (Upper Mid-Range) | Ultra / Next-Gen Tier (Flagships) |
| :--- | :--- | :--- | :--- |
| **Internal Resolution** | 720p + Bilinear/Spatial Upscale | 800p–900p + **Snapdragon GSR / FSR** | 1080p + **Temporal Upscaling (TSR/FSR2)** |
| **Shadows (CSM)** | 2 Cascades (50m range, 1024px) | 3 Cascades (80m range, 2048px) | 3 Cascades + Contact Shadows |
| **Reflections** | Time-sliced Sky Cubemap | Sky Cubemap + Screen-Space Planar Wet Road | **Vulkan Hardware Ray-Traced Reflections** (`VK_KHR_ray_query`) on car bodies |
| **Shading Rate** | Uniform 1x1 | **Hardware VRS** (`VK_KHR_fragment_shading_rate`) 2x2 on screen edges at high speed | Hardware VRS + Per-Object Motion Blur |
| **Tonemapping** | ACES Filmic (Approx) | ACES Filmic + Bloom + Auto-Exposure | ACES Filmic + High-Quality Bloom + Lens Flare |
