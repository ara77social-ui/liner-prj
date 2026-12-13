#include <chrono>
#include <cstdint>

#include <android/looper.h>
#include <android/native_window.h>
#include <game-activity/native_app_glue/android_native_app_glue.h>

#include <entt/entt.hpp>
#include <glm/glm.hpp>

#include "core/log.h"
#include "core/types.h"
#include "rhi_vulkan/vk_context.h"

namespace {

struct EngineAppState {
    hm::rhi::VkContext vkContext;
    entt::registry ecsRegistry;
    bool hasFocus = false;
    bool windowReady = false;
    bool initializedOnce = false;
};

struct TransformTag {
    glm::vec3 position{0.0f, 0.0f, 0.0f};
};

void ConfigureHighRefreshRate(ANativeWindow* window) {
    if (!window) {
        return;
    }
    // Request 120Hz display pacing on Android 11+ (API 30+); falls back cleanly to 60/90Hz
    ANativeWindow_setFrameRate(
        window, 120.0f, ANATIVEWINDOW_FRAME_RATE_COMPATIBILITY_DEFAULT);
}

void HandleAppCommand(android_app* app, int32_t cmd) {
    auto* state = static_cast<EngineAppState*>(app->userData);
    if (!state) {
        return;
    }

    switch (cmd) {
        case APP_CMD_INIT_WINDOW:
            if (app->window != nullptr) {
                ConfigureHighRefreshRate(app->window);
                if (!state->initializedOnce) {
                    const char* cacheDir = app->activity ? app->activity->internalDataPath : nullptr;
                    AAssetManager* assetMgr = app->activity ? app->activity->assetManager : nullptr;
                    state->windowReady = state->vkContext.Initialize(app->window, assetMgr, cacheDir);
                    state->initializedOnce = state->windowReady;
                } else {
                    state->windowReady = state->vkContext.OnWindowRecreated(app->window);
                }
            }
            break;

        case APP_CMD_TERM_WINDOW:
            state->windowReady = false;
            state->vkContext.OnWindowDestroyed();
            break;

        case APP_CMD_WINDOW_RESIZED:
            if (app->window != nullptr && state->initializedOnce) {
                state->windowReady = state->vkContext.OnWindowRecreated(app->window);
            }
            break;

        case APP_CMD_GAINED_FOCUS:
            state->hasFocus = true;
            break;

        case APP_CMD_LOST_FOCUS:
            state->hasFocus = false;
            break;

        default:
            break;
    }
}

bool FilterMotionEvent(const GameActivityMotionEvent* /*event*/) {
    return true;
}

bool FilterKeyEvent(const GameActivityKeyEvent* /*event*/) {
    return true;
}

}  // namespace

extern "C" void android_main(android_app* app) {
    HM_LOGI("Horizon-M Phase 1 booting (C++20 / Vulkan 1.3 / arm64-v8a)...");

    EngineAppState state{};
    app->userData = &state;
    app->onAppCmd = HandleAppCommand;

    android_app_set_motion_event_filter(app, FilterMotionEvent);
    android_app_set_key_event_filter(app, FilterKeyEvent);

    // Sanity-verify EnTT ECS + GLM NEON compilation under -fno-exceptions -fno-rtti
    const entt::entity probeEntity = state.ecsRegistry.create();
    state.ecsRegistry.emplace<TransformTag>(probeEntity, glm::vec3{0.0f, 1.0f, 0.0f});
    HM_LOGI("EnTT ECS & GLM NEON initialized (active probe entities: %zu).",
            static_cast<hm::usize>(state.ecsRegistry.view<TransformTag>().size()));

    using Clock = std::chrono::steady_clock;
    const auto startTime = Clock::now();
    auto lastFpsLogTime = startTime;
    hm::u32 frameCounter = 0;

    while (!app->destroyRequested) {
        int events = 0;
        android_poll_source* source = nullptr;

        while (ALooper_pollOnce((state.windowReady && state.hasFocus) ? 0 : -1,
                                nullptr, &events,
                                reinterpret_cast<void**>(&source)) >= 0) {
            if (source != nullptr) {
                source->process(app, source);
            }
            if (app->destroyRequested) {
                break;
            }
        }

        if (app->destroyRequested) {
            break;
        }

        // Drain input buffers to keep GameActivity responsive without allocations
        android_input_buffer* inputBuffer = android_app_swap_input_buffers(app);
        if (inputBuffer != nullptr) {
            android_app_clear_motion_events(inputBuffer);
            android_app_clear_key_events(inputBuffer);
        }

        if (state.windowReady && state.vkContext.IsReady()) {
            const auto now = Clock::now();
            const hm::f32 elapsedSeconds =
                std::chrono::duration<hm::f32>(now - startTime).count();

            if (state.vkContext.RenderFrame(elapsedSeconds)) {
                ++frameCounter;
                const hm::f64 logIntervalSec =
                    std::chrono::duration<hm::f64>(now - lastFpsLogTime).count();
                if (logIntervalSec >= 2.0) {
                    const hm::f64 fps = static_cast<hm::f64>(frameCounter) / logIntervalSec;
                    const hm::f64 avgMs = (logIntervalSec * 1000.0) / static_cast<hm::f64>(frameCounter);
                    HM_LOGI("Frame pacing: %.1f FPS (avg %.2f ms/frame)", fps, avgMs);
                    frameCounter = 0;
                    lastFpsLogTime = now;
                }
            }
        }
    }

    state.vkContext.Shutdown();
    HM_LOGI("Horizon-M Phase 1 shutdown complete.");
}
