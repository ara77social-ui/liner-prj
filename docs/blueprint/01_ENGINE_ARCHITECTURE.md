# 01. Custom Modular C++20 Engine Architecture

## 1. Core Library Stack (All Open-Source, Permissive Licenses)
| Subsystem | Library | License | Rationale |
| :--- | :--- | :--- | :--- |
| **Graphics API** | **Vulkan 1.3** (+ `volk` meta-loader + `VMA` allocator) | MIT | Direct TBDR subpass control, multi-threaded command recording, modern extensions (VRS, RT). |
| **Physics** | **Jolt Physics** (`VehicleConstraint`) | MIT | Multi-threaded, cache-friendly, AAA-grade vehicle suspension & collision. |
| **ECS / Scene** | **EnTT** | MIT | Header-only, Data-Oriented Design (contiguous arrays for L1/L2 CPU cache efficiency). |
| **Math** | **GLM** (with ARM NEON SIMD enabled) | MIT | Industry-standard GLSL-compatible math library. |
| **Asset Loading** | **fastgltf** + **KTX-Software (`libktx`)** | MIT / Apache-2.0 | Fast glTF 2.0 mesh/scene parsing + native GPU-compressed ASTC/KTX2 texture loading. |
| **Audio** | **miniaudio** | MIT-0 | Single-header, low-latency Android AAudio backend with 3D spatialization. |
| **Platform Layer** | **Android GameActivity** (AGDK) | Apache-2.0 | Modern official C++ Android lifecycle, touch/gamepad input, and ANativeWindow handling. |
| **Shader Compiler** | **shaderc / glslc** (offline in CI) | Apache-2.0 | Compiles GLSL 450/460 to optimized SPIR-V at build time (zero runtime GLSL parsing). |

## 2. Repository Directory Structure
```text
HorizonM/
├── .github/workflows/
│   └── build-android.yml         # Automated arm64-v8a APK build on GitHub Actions
├── android/                      # Gradle + GameActivity Android wrapper
│   ├── app/
│   │   ├── build.gradle.kts
│   │   └── src/main/
│   │       ├── AndroidManifest.xml
│   │       └── cpp/main_android.cpp
├── assets/                       # glTF models, KTX2/ASTC textures, audio, world chunks
├── shaders/                      # GLSL shaders compiled to SPIR-V during build
│   ├── gbuffer.vert / .frag
│   ├── deferred_lighting.vert / .frag
│   ├── forward_clearcoat.vert / .frag
│   ├── sky_atmosphere.frag
│   └── post_upscale_tonemap.frag
├── engine/
│   ├── core/                     # Memory Arenas, Job System, Logger, Profiler, FileIO
│   ├── ecs/                      # EnTT component definitions & systems
│   ├── rhi_vulkan/               # Vulkan Instance, Device, Swapchain, VMA, Subpasses, PipelineCache
│   ├── renderer/                 # Mobile Deferred Renderer, CSM, Sky, Weather, PostFX
│   ├── physics/                  # Jolt wrapper, VehicleController, TireModel
│   ├── world/                    # Async Chunk Streamer, HLOD Manager, Spatial Grid
│   └── audio/                    # Engine RPM synthesizer / sample blender + spatial audio
├── game/                         # Racing game logic, HUD, Camera, Input mapping
├── third_party/                  # Git submodules / FetchContent (Jolt, EnTT, GLM, VMA, volk, fastgltf)
└── CMakeLists.txt                # Root CMake configuration
```

## 3. Threading & Memory Architecture
### Multi-Threaded Job System (Big.LITTLE Aware)
Mobile SoCs share a thermal budget between CPU and GPU. Keep CPU work short and parallelized:
1. **Main / Render Thread:** Android input polling, ECS render-state snapshot, Vulkan frame submission.
2. **Physics Thread (Fixed 120Hz):** Runs Jolt Physics vehicle step independently. Publishes interpolated transforms to a lock-free double buffer so 60Hz/90Hz/120Hz displays remain silky smooth.
3. **Async Streaming & I/O Thread:** Loads/unloads open-world glTF chunks and KTX2 textures into staging buffers without stalling the render thread.
4. **Worker Pool (2–4 threads):** Parallel secondary Vulkan Command Buffer recording, frustum/occlusion culling, and particle updates.

### Zero Runtime Allocation Rule
- Pre-allocate fixed **Linear/Frame Arenas** (reset every frame) and **Pool Allocators** for vehicles, particles, decals, and chunks during level load.
- Avoid `new`/`delete`, `std::vector` resizing, or dynamic `std::string` allocations inside the hot per-frame loop to eliminate frame-time spikes.
