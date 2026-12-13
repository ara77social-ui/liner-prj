# 03. Open-World Streaming & Dynamic Weather (Forza Horizon 5 Blueprint)

## 1. Starter Open-World Scope (Expandable)
Start with a dense, visually diverse **4 km × 4 km** map divided into **256m × 256m spatial chunks** (16×16 grid) featuring 3 distinct interconnected biomes:
1. **Alpine Mountain Pass:** Hairpin turns, guardrails, elevation changes, pine forests, dramatic sunrise/fog.
2. **Coastal Highway:** Long high-speed straights, ocean reflections, cliffs, golden-hour lighting.
3. **Neon Urban District:** Wet asphalt streets, tunnels, streetlamps, and dynamic night lighting to showcase the Mobile Deferred Renderer.

## 2. Seamless Streaming at 300+ km/h
- **Predictive Ring Streaming:** Based on the vehicle's velocity vector, load chunks ahead in a forward-biased radius (Active High-Detail Ring: ~512m; Medium LOD Ring: ~1.2km; HLOD Horizon Ring: >1.2km).
- **Zero-Hitch Upload Budget:** Cap GPU staging buffer uploads (meshes/textures) to **2–4 MB per frame** via Vulkan transfer queue (or async time-sliced copy) so streaming never causes frame drops.
- **Aggressive HLOD & GPU Instancing:**
  - Distant buildings, cliffs, and road segments merge into single low-poly HLOD proxy meshes.
  - Trees, lampposts, road signs, rocks, and guardrails render via **Indirect GPU Instancing** (`vkCmdDrawIndexedIndirect`) in single draw calls per biome batch.
- **Occlusion & Frustum Culling:** Run SIMD-accelerated frustum culling + Hi-Z (Hierarchical Z-Buffer) occlusion culling to skip geometry hidden behind hills or city blocks.

## 3. Dynamic Time-of-Day (ToD) & Weather System
Because sun angle and weather change continuously, static baked lightmaps are replaced by an efficient dynamic atmosphere stack:

### Atmosphere & Lighting
- **Physical Sky Atmosphere:** Precompute low-res transmittance & multi-scattering LUTs (Look-Up Tables) and update the Sky-View LUT only when sun elevation or weather state changes significantly.
- **Time-Sliced Reflection Cubemap:** Update the dynamic environment cubemap (for car paint reflections) **one face per frame** (6 frames for a full refresh, amortized over 100ms) at 128×128 or 256×256 resolution, followed by mipmap pre-filtering.
- **Exponential Height Fog:** Synchronized with Sky Atmosphere scattering color to create Forza-style atmospheric depth, desert haze, or dense rain mist at a fraction of full volumetric fog cost.

### Dynamic Wetness & Rain Shader System (Signature Forza Look)
Drive all world materials from a single uniform block (`WeatherUBO`):
- `float Global_Wetness` (`0.0` dry → `1.0` soaked)
- `float Rain_Intensity` (`0.0` clear → `1.0` heavy storm)
- `float Wind_Speed`, `vec2 Wind_Direction`

**Shader Behavior in G-Buffer Pass (`gbuffer.frag`):**
1. **Porosity Darkening:** Multiply Albedo by `mix(1.0, 0.55, Global_Wetness * Porosity)` to simulate water absorption in asphalt/concrete.
2. **Puddle Formation:** Compare road `HeightMap` against `1.0 - Global_Wetness`. Where puddles form:
   - Force `Roughness` to `0.04–0.08` (mirror-like reflections of headlights and sky).
   - Flatten surface normal toward `(0, 1, 0)`.
   - Blend an animated **Rain Ripple Normal Map** (2-channel tiled normal sheet or lightweight analytic ring function) scaled by `Rain_Intensity`.
3. **Car Body Water Droplets:** On `ShadingModelID == 1` (Car Clearcoat), animate sliding water streaks on side windows/hood driven by vehicle speed vector.
