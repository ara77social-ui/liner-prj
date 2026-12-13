# 06. Asset Pipeline: AI-Generated & High-Quality Free Assets

## 1. Sourcing Strategy (High Quality + Commercial-Safe Licenses)
Prioritize **CC0** (Public Domain) and **MIT** assets; use **CC-BY** with proper attribution. Avoid GPL / CC-BY-SA assets for closed-source commercial releases.

| Asset Type | Recommended Free / Open Sources | AI-Assisted Generation Options |
| :--- | :--- | :--- |
| **PBR Textures (Asphalt, Concrete, Carbon, Metal)** | **Poly Haven** (CC0), **AmbientCG** (CC0), **Material Maker** (MIT procedural) | AI Seamless PBR Texture generators (prompt for Albedo, then extract/refine Normal + ORM in Material Maker). |
| **Sky HDRIs & Reflections** | **Poly Haven** (CC0 2K–4K HDRIs for initial testing before physical sky) | AI 360° equirectangular skybox generation for stylized biomes. |
| **Vehicles (3D Meshes)** | **Sketchfab** (filter: CC0 / CC-BY), **BlenderKit** (Free tier) | AI Image-to-3D / Text-to-3D (e.g., Meshy, Tripo3D, Rodin) for custom non-trademarked concept sports cars & props. |
| **Props & Foliage** | **Poly Haven** (CC0 photogrammetry rocks/trees), **Quaternius / Kenney** (prototyping) | AI 3D generation for roadside signs, barriers, buildings, and biome landmarks. |
| **Audio (Engine, Tires, Rain, Wind)** | **Freesound.org** (filter: CC0) | AI SFX generators for rain ambiance, wind loops, and impact sounds. |

## 2. Mandatory Optimization Pass (Before Engine Import)
Raw AI-generated 3D meshes and high-poly Sketchfab models are **never mobile-ready** out of the box. Every asset must pass this pipeline:
1. **Trademark Sanitization:** Remove real-world car brand badges and slightly tweak headlight/grille geometry on real-car base meshes to avoid trademark infringement.
2. **Retopology & Decimation:** Reduce AI/high-poly meshes to target budgets (15k–30k tris for hero cars; 500–2k tris for roadside props) and bake high-poly details into a clean Normal Map.
3. **LOD Generation:** Export `LOD0`, `LOD1`, `LOD2`, `LOD3` meshes (can be automated via `meshoptimizer` in our C++ asset conditioning tool).
4. **Format Standardization:**
   - Meshes & Scenes → **`glTF 2.0 (.glb)`** with quantized vertices.
   - Textures → **`KTX2` with `ASTC` block compression** (via `toktx` CLI tool in CI or offline script).
