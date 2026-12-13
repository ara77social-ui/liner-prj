#pragma once

#include <array>
#include <cstdint>

#include <volk.h>
#include <vk_mem_alloc.h>

#include "core/types.h"

struct ANativeWindow;
struct AAssetManager;

namespace hm::rhi {

struct DeviceCapabilities {
    char deviceName[VK_MAX_PHYSICAL_DEVICE_NAME_SIZE]{};
    const char* vendorName = "Unknown";
    u32 vendorId = 0;
    u32 driverVersion = 0;
    u32 apiVersion = 0;

    bool supportsVulkan13 = false;
    bool supportsLazyAllocation = false;
    bool isLikelyTBDR = false;
    bool supportsVRS = false;
    bool supportsPipelineVRS = false;
    bool supportsAttachmentVRS = false;
    bool supportsRayQuery = false;
    bool supportsFloat16 = false;
    bool supportsASTC_LDR = false;

    u32 maxColorAttachments = 0;
    u32 maxInputAttachments = 0;
    u32 maxPushConstantsSize = 0;
};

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
};

}  // namespace hm::rhi
