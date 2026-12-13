# 05. Mobile Optimization & Profiling Checklist

## 1. Geometry & Asset Optimization
- [ ] **Hero Vehicle Budget:** 15,000–30,000 triangles (LOD0), dropping to ~8,000 (LOD1), ~3,000 (LOD2), ~800 (LOD3).
- [ ] **High-to-Low Poly Baking:** Bake bevels, vents, and micro-details into Normal Maps; keep silhouettes clean without micro-triangles (avoid sub-pixel triangles that cause 2x2 quad overdraw).
- [ ] **Vertex Compression:** Quantize normals/tangents (`10_10_10_2` or `SNORM16`) and UVs (`FP16`) to cut vertex bandwidth in half.
- [ ] **Material & Draw Call Consolidation:** Pack vehicle interior/trim textures into 1–2 Texture Atlases. Target **< 150–300 Draw Calls** per frame on mid-range mobile.

## 2. Texture & Memory Bandwidth Optimization
- [ ] **Native ASTC Compression (`.ktx2`):** Compress all textures to hardware-native **ASTC** (`4x4` for Normal/Hero Car paint, `6x6` for Albedo/Roughness/Environment, `8x8` for distant terrain/masks). Never ship uncompressed PNG/JPG into VRAM.
- [ ] **Mipmapping + Anisotropic Filtering:** Mandatory mipmaps on all textures (prevents shimmering on asphalt and improves GPU texture cache hit rate). Cap Anisotropic Filtering at 4x–8x.
- [ ] **Channel Packing:** Pack ORM textures into a single image: `R = Ambient Occlusion`, `G = Roughness`, `B = Metallic`, `A = Wetness/Porosity`.

## 3. Vulkan & GPU Pipeline Optimization
- [ ] **On-Chip G-Buffer:** Verify via RenderDoc/AGI that G-Buffer attachments use `LOAD_OP_CLEAR` and `STORE_OP_DONT_CARE` with `TRANSIENT_ATTACHMENT` so zero G-Buffer bytes touch DRAM.
- [ ] **Front-to-Back Sorting:** Sort opaque meshes near-to-far before Subpass 0 to maximize Early-Z hardware rejection.
- [ ] **Pipeline Cache:** Save/load `VkPipelineCache` to Android internal storage; pre-warm shaders during startup.
- [ ] **FP16 Everywhere Possible:** Audit fragment shaders to ensure color/lighting math uses `mediump` / `float16_t`.

## 4. Thermal & Rooted Android Profiling Workflow
Because testing happens on a rooted Android device (`arm64-v8a`), verify real performance with:
- **CPU Hotspots:** `simpleperf record -p <pid> --duration 15` to verify Physics & Render threads stay under frame budget (< 8.3ms for 120Hz or < 16.6ms for 60Hz).
- **GPU & Thermal Monitoring:** Read `/sys/class/kgsl/kgsl-3d0/gpu_busy_percentage` (Adreno) or Mali equivalents + `/sys/class/thermal/thermal_zone*/temp` during a 15-minute sustained driving test to ensure zero thermal throttling.
- **Frame Pacing:** Integrate Android **Swappy** (Frame Pacing Library) to eliminate micro-stutter on 60/90/120Hz displays.
