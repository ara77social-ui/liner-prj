# 07. No-Terminal Build & CI/CD Pipeline (AI Studio → GitHub Actions → Android)

Since AI Studio runs in a prompt-only workflow without a local Android NDK terminal, compilation is automated via **GitHub Actions** (free Ubuntu runners come pre-installed with Android SDK, NDK, and Java).

## 1. Workflow Loop
1. **AI Studio** generates/updates C++20, GLSL, CMake, and Gradle files according to the current Milestone.
2. **Developer** commits/uploads those files to the GitHub repository (via GitHub Web UI or mobile Git client).
3. **GitHub Actions** automatically compiles shaders (`glslc` → `.spv`), cross-compiles C++ for `arm64-v8a`, packages `app-debug.apk`, and uploads it as a downloadable **Artifact**.
4. **Developer** downloads `app-debug.apk` directly on their Android device, installs it, and tests/profiles on real hardware.

## 2. Reference `.github/workflows/build-android.yml`
```yaml
name: Build Horizon-M Android APK (arm64-v8a)

on:
  push:
    branches: [ "main" ]
  workflow_dispatch:

jobs:
  build:
    runs-on: ubuntu-latest
    steps:
      - name: Checkout Repository
        uses: actions/checkout@v4
        with:
          submodules: recursive

      - name: Set up JDK 17
        uses: actions/setup-java@v4
        with:
          distribution: 'temurin'
          java-version: '17'

      - name: Setup Android NDK & Vulkan Shader Compiler
        run: |
          echo "ANDROID_NDK_HOME=$ANDROID_NDK_LATEST_HOME" >> $GITHUB_ENV
          $ANDROID_HOME/cmdline-tools/latest/bin/sdkmanager "ndk;27.0.12077973" "cmake;3.22.1"

      - name: Compile GLSL Shaders to SPIR-V
        run: |
          GLSLC="$ANDROID_NDK_LATEST_HOME/shader-tools/linux-x86_64/glslc"
          mkdir -p android/app/src/main/assets/shaders
          for shader in shaders/*.vert shaders/*.frag shaders/*.comp; do
            [ -e "$shader" ] || continue
            "$GLSLC" -O "$shader" -o "android/app/src/main/assets/shaders/$(basename "$shader").spv"
          done

      - name: Build arm64-v8a Debug APK
        working-directory: android
        run: |
          chmod +x gradlew
          ./gradlew assembleDebug

      - name: Upload APK Artifact
        uses: actions/upload-artifact@v4
        with:
          name: HorizonM-arm64-debug-apk
          path: android/app/build/outputs/apk/debug/app-debug.apk
```

## 3. Fast Rooted-Device Iteration (Optional)
Once the Host APK is installed once, for rapid C++ iteration you can also add a workflow artifact that uploads only `libhorizon_engine.so` for direct replacement/testing on a rooted Android device.
