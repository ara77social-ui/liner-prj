# Project Horizon-M: High-Performance Mobile Open-World Racing Engine & Game

## 1. Project Vision & Target Benchmark
- **Genre:** Open-World Arcade-Sim ("Simcade") Racing Game inspired by *Forza Horizon 5*.
- **Target Platform:** Android (`arm64-v8a`, Android API 30+, Vulkan 1.3 capable GPUs: Adreno / Mali / Immortalis).
- **Primary Priority:** Maximum runtime performance (locked 60/120 FPS), smooth frame pacing (zero stutter), thermal efficiency (minimal throttling), and modern upgradable graphics features.
- **APK Size Policy:** **Unrestricted.** Prioritize runtime speed over disk size—prefer pre-computed data, high-res ASTC textures, and pre-warmed shader caches over heavy real-time procedural math.
- **Engine Policy:** Custom Modular C++20 Engine (No Unreal Engine, No Unity, No Godot). Built from battle-tested open-source C++ libraries tailored strictly for open-world mobile racing.

## 2. Core Technical Pillars
1. **Rendering:** Custom **Vulkan 1.3 Mobile Deferred Renderer** engineered specifically for Tile-Based Deferred Rendering (TBDR) mobile GPUs using subpasses and on-chip tile memory.
2. **Physics:** **Jolt Physics** (multi-threaded C++, deterministic 120Hz fixed-timestep vehicle simulation decoupled from rendering).
3. **Architecture:** Data-Oriented Design (DOD) using **EnTT** (ECS) and **Zero Runtime Allocation** (Arena/Pool allocators during gameplay).
4. **World & Atmosphere:** Grid-based asynchronous open-world streaming, aggressive HLODs, dynamic Time-of-Day (ToD), and real-time weather (`Global_Wetness`, puddles, reflections).
5. **Upgradable Graphics Stack:** Tiered hardware scalability supporting Upscaling (Snapdragon GSR / FSR2 / TSR-style), Variable Rate Shading (VRS), and optional Hardware Ray-Traced Reflections on flagship SoCs.

## 3. Strict Operating Rules for AI Studio
- **No Terminal Assumptions:** The developer operates via AI Studio prompts and does not have direct terminal access inside AI Studio. Always output complete, self-contained, copy-paste-ready source files with exact relative file paths.
- **Build Target:** Every milestone must remain buildable via **GitHub Actions** (`arm64-v8a` Android NDK + CMake + Gradle) producing a testable `app-debug.apk`.
- **Phased Execution:** Never dump half-finished monolithic files. Follow `08_ROADMAP_MILESTONES.md` phase by phase, verifying compilation contracts (headers, CMake targets, Vulkan validation cleanliness) at every step.
- **Modern C++20:** Use clean, readable C++20 without exceptions (`-fno-exceptions`) and without RTTI (`-fno-rtti`) in engine core modules for minimal binary overhead and predictable performance.
