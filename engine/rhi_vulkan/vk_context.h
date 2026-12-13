#pragma once

#include <array>
#include <cstdint>

#include <volk.h>
#include <vk_mem_alloc.h>

#include "core/types.h"
#include "rhi_vulkan/graphics_profile.h"

struct ANativeWindow;
struct AAssetManager;

namespace hm::rhi {

class VkContext {
public:
    static constexpr u32 kMaxFramesInFlight = 2;
    static constexpr u32 kMaxSwapchainImages = 8;

    VkContext() = default;
    ~VkContext();

    HM_NON_COPYABLE(VkContext);

    bool Initialize(ANativeWindow* window, AAssetManager* assetManager, const char* cacheDir);
    void Shutdown();

    // Android lifecycle handlers (surface recreation / app backgrounding)
    bool OnWindowRecreated(ANativeWindow* window);
    void OnWindowDestroyed();

    // Renders one animated Phase 1 test frame with zero heap allocations
    bool RenderFrame(f32 elapsedSeconds);

    bool IsReady() const { return m_initialized && m_swapchain != VK_NULL_HANDLE; }
    const DeviceCapabilities& GetCapabilities() const { return m_caps; }
    const GraphicsProfile& GetGraphicsProfile() const { return m_profile; }
    VkExtent2D GetSwapchainExtent() const { return m_swapchainExtent; }

    void LogCapabilities() const;

private:
    struct FrameSync {
        VkCommandPool commandPool = VK_NULL_HANDLE;
        VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
        VkSemaphore imageAvailableSemaphore = VK_NULL_HANDLE;
        VkFence inFlightFence = VK_NULL_HANDLE;
    };

    struct FramePushConstants {
        f32 time;
        f32 aspect;
        f32 pad0;
        f32 pad1;
    };

    bool CreateInstance();
    bool SelectPhysicalDevice();
    void QueryCapabilities(VkPhysicalDevice physDevice);
    bool CreateLogicalDevice();
    bool CreateAllocator();
    bool CreateSurface(ANativeWindow* window);
    bool CreateSwapchain();
    void DestroySwapchain();
    bool RecreateSwapchain();
    bool CreateRenderPass();
    bool CreateFramebuffers();
    void DestroyFramebuffers();
    bool CreatePipelineCache();
    void SavePipelineCache() const;
    bool CreateTestPipeline();
    void DestroyTestPipeline();
    bool CreateFrameSyncObjects();
    void DestroyFrameSyncObjects();

    VkShaderModule LoadShaderModuleFromAsset(const char* assetPath) const;
    static const char* ResolveVendorName(u32 vendorId);

    bool m_initialized = false;
    ANativeWindow* m_window = nullptr;
    AAssetManager* m_assetManager = nullptr;
    char m_pipelineCachePath[512]{};

    VkInstance m_instance = VK_NULL_HANDLE;
    VkPhysicalDevice m_physicalDevice = VK_NULL_HANDLE;
    VkDevice m_device = VK_NULL_HANDLE;
    VmaAllocator m_allocator = VK_NULL_HANDLE;

    u32 m_graphicsQueueFamily = UINT32_MAX;
    VkQueue m_graphicsQueue = VK_NULL_HANDLE;

    VkSurfaceKHR m_surface = VK_NULL_HANDLE;
    VkSwapchainKHR m_swapchain = VK_NULL_HANDLE;
    VkFormat m_swapchainFormat = VK_FORMAT_UNDEFINED;
    VkExtent2D m_swapchainExtent{0, 0};
    VkSurfaceTransformFlagBitsKHR m_preTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;

    u32 m_swapchainImageCount = 0;
    std::array<VkImage, kMaxSwapchainImages> m_swapchainImages{};
    std::array<VkImageView, kMaxSwapchainImages> m_swapchainImageViews{};
    std::array<VkFramebuffer, kMaxSwapchainImages> m_framebuffers{};
    std::array<VkSemaphore, kMaxSwapchainImages> m_renderFinishedSemaphores{};

    VkRenderPass m_renderPass = VK_NULL_HANDLE;
    VkPipelineCache m_pipelineCache = VK_NULL_HANDLE;
    VkPipelineLayout m_pipelineLayout = VK_NULL_HANDLE;
    VkPipeline m_testPipeline = VK_NULL_HANDLE;

    std::array<FrameSync, kMaxFramesInFlight> m_frames{};
    u32 m_currentFrame = 0;

    DeviceCapabilities m_caps{};
    GraphicsProfile m_profile{};
};

}  // namespace hm::rhi
