#include "rhi_vulkan/vk_context.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <vector>

#include <android/asset_manager.h>
#include <android/native_window.h>

#include "core/log.h"

namespace hm::rhi {

namespace {

bool HasExtension(const std::vector<VkExtensionProperties>& available, const char* name) {
    for (const auto& ext : available) {
        if (std::strcmp(ext.extensionName, name) == 0) {
            return true;
        }
    }
    return false;
}

}  // namespace

VkContext::~VkContext() {
    Shutdown();
}

const char* VkContext::ResolveVendorName(u32 vendorId) {
    switch (vendorId) {
        case 0x5143: return "Qualcomm (Adreno)";
        case 0x13B5: return "ARM (Mali / Immortalis)";
        case 0x1010: return "Imagination (PowerVR)";
        case 0x144D: return "Samsung (Xclipse)";
        case 0x10DE: return "NVIDIA";
        case 0x1002: return "AMD";
        case 0x8086: return "Intel";
        default:     return "Unknown GPU Vendor";
    }
}

bool VkContext::Initialize(ANativeWindow* window, AAssetManager* assetManager, const char* cacheDir) {
    if (m_initialized) {
        return true;
    }

    if (!window || !assetManager) {
        HM_LOGE("VkContext::Initialize failed: null window or assetManager.");
        return false;
    }

    m_window = window;
    m_assetManager = assetManager;

    if (cacheDir && cacheDir[0] != '\0') {
        std::snprintf(m_pipelineCachePath, sizeof(m_pipelineCachePath),
                      "%s/horizon_pipeline_cache.bin", cacheDir);
    }

    if (volkInitialize() != VK_SUCCESS) {
        HM_LOGE("volkInitialize() failed — Vulkan loader is unavailable on this device.");
        return false;
    }

    if (!CreateInstance()) {
        Shutdown();
        return false;
    }

    if (!CreateSurface(window)) {
        Shutdown();
        return false;
    }

    if (!SelectPhysicalDevice()) {
        Shutdown();
        return false;
    }

    LogCapabilities();

    if (!CreateLogicalDevice()) {
        Shutdown();
        return false;
    }

    if (!CreateAllocator()) {
        Shutdown();
        return false;
    }

    if (!CreatePipelineCache()) {
        Shutdown();
        return false;
    }

    if (!CreateSwapchain()) {
        Shutdown();
        return false;
    }

    if (!CreateRenderPass()) {
        Shutdown();
        return false;
    }

    if (!CreateFramebuffers()) {
        Shutdown();
        return false;
    }

    if (!CreateTestPipeline()) {
        Shutdown();
        return false;
    }

    if (!CreateFrameSyncObjects()) {
        Shutdown();
        return false;
    }

    m_initialized = true;
    HM_LOGI("Vulkan 1.3 bootstrap initialized cleanly (%ux%u).",
            m_swapchainExtent.width, m_swapchainExtent.height);
    return true;
}

void VkContext::Shutdown() {
    if (m_device != VK_NULL_HANDLE) {
        vkDeviceWaitIdle(m_device);
    }

    SavePipelineCache();
    DestroyFrameSyncObjects();
    DestroyTestPipeline();
    DestroyFramebuffers();

    if (m_renderPass != VK_NULL_HANDLE) {
        vkDestroyRenderPass(m_device, m_renderPass, nullptr);
        m_renderPass = VK_NULL_HANDLE;
    }

    DestroySwapchain();

    if (m_pipelineCache != VK_NULL_HANDLE) {
        vkDestroyPipelineCache(m_device, m_pipelineCache, nullptr);
        m_pipelineCache = VK_NULL_HANDLE;
    }

    if (m_allocator != VK_NULL_HANDLE) {
        vmaDestroyAllocator(m_allocator);
        m_allocator = VK_NULL_HANDLE;
    }

    if (m_device != VK_NULL_HANDLE) {
        vkDestroyDevice(m_device, nullptr);
        m_device = VK_NULL_HANDLE;
    }

    if (m_surface != VK_NULL_HANDLE) {
        vkDestroySurfaceKHR(m_instance, m_surface, nullptr);
        m_surface = VK_NULL_HANDLE;
    }

    if (m_instance != VK_NULL_HANDLE) {
        vkDestroyInstance(m_instance, nullptr);
        m_instance = VK_NULL_HANDLE;
    }

    m_physicalDevice = VK_NULL_HANDLE;
    m_graphicsQueue = VK_NULL_HANDLE;
    m_graphicsQueueFamily = UINT32_MAX;
    m_window = nullptr;
    m_initialized = false;
}

bool VkContext::OnWindowRecreated(ANativeWindow* window) {
    if (!m_initialized) {
        return Initialize(window, m_assetManager, nullptr);
    }

    m_window = window;
    vkDeviceWaitIdle(m_device);

    DestroyFramebuffers();
    DestroySwapchain();

    if (m_surface != VK_NULL_HANDLE) {
        vkDestroySurfaceKHR(m_instance, m_surface, nullptr);
        m_surface = VK_NULL_HANDLE;
    }

    if (!CreateSurface(window)) {
        return false;
    }

    if (!CreateSwapchain()) {
        return false;
    }

    return CreateFramebuffers();
}

void VkContext::OnWindowDestroyed() {
    if (!m_initialized) {
        return;
    }

    vkDeviceWaitIdle(m_device);
    DestroyFramebuffers();
    DestroySwapchain();

    if (m_surface != VK_NULL_HANDLE) {
        vkDestroySurfaceKHR(m_instance, m_surface, nullptr);
        m_surface = VK_NULL_HANDLE;
    }

    m_window = nullptr;
}

bool VkContext::CreateInstance() {
    u32 instanceVersion = VK_API_VERSION_1_0;
    if (vkEnumerateInstanceVersion != nullptr) {
        vkEnumerateInstanceVersion(&instanceVersion);
    }

    const u32 targetApiVersion = (instanceVersion >= VK_API_VERSION_1_3)
                                     ? VK_API_VERSION_1_3
                                     : instanceVersion;

    VkApplicationInfo appInfo{};
    appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    appInfo.pApplicationName = "Horizon-M";
    appInfo.applicationVersion = VK_MAKE_API_VERSION(0, 0, 1, 0);
    appInfo.pEngineName = "Horizon-M Engine";
    appInfo.engineVersion = VK_MAKE_API_VERSION(0, 0, 1, 0);
    appInfo.apiVersion = targetApiVersion;

    const char* extensions[] = {
        VK_KHR_SURFACE_EXTENSION_NAME,
        VK_KHR_ANDROID_SURFACE_EXTENSION_NAME,
    };

    VkInstanceCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    createInfo.pApplicationInfo = &appInfo;
    createInfo.enabledExtensionCount = static_cast<u32>(std::size(extensions));
    createInfo.ppEnabledExtensionNames = extensions;

    VkResult res = vkCreateInstance(&createInfo, nullptr, &m_instance);
    if (res != VK_SUCCESS) {
        HM_LOGE("vkCreateInstance failed (VkResult=%d).", static_cast<int>(res));
        return false;
    }

    volkLoadInstance(m_instance);
    return true;
}

bool VkContext::CreateSurface(ANativeWindow* window) {
    VkAndroidSurfaceCreateInfoKHR createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR;
    createInfo.window = window;

    VkResult res = vkCreateAndroidSurfaceKHR(m_instance, &createInfo, nullptr, &m_surface);
    if (res != VK_SUCCESS) {
        HM_LOGE("vkCreateAndroidSurfaceKHR failed (VkResult=%d).", static_cast<int>(res));
        return false;
    }
    return true;
}

bool VkContext::SelectPhysicalDevice() {
    u32 gpuCount = 0;
    vkEnumeratePhysicalDevices(m_instance, &gpuCount, nullptr);
    if (gpuCount == 0) {
        HM_LOGE("No Vulkan-compatible physical devices found.");
        return false;
    }

    std::vector<VkPhysicalDevice> devices(gpuCount);
    vkEnumeratePhysicalDevices(m_instance, &gpuCount, devices.data());

    for (VkPhysicalDevice candidate : devices) {
        u32 queueFamilyCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &queueFamilyCount, nullptr);
        std::vector<VkQueueFamilyProperties> families(queueFamilyCount);
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &queueFamilyCount, families.data());

        for (u32 i = 0; i < queueFamilyCount; ++i) {
            if ((families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) == 0) {
                continue;
            }
            VkBool32 presentSupport = VK_FALSE;
            vkGetPhysicalDeviceSurfaceSupportKHR(candidate, i, m_surface, &presentSupport);
            if (presentSupport == VK_TRUE) {
                m_physicalDevice = candidate;
                m_graphicsQueueFamily = i;
                QueryCapabilities(candidate);
                m_profile = SelectOptimalGraphicsProfile(m_caps);
                return true;
            }
        }
    }

    HM_LOGE("Failed to find a Vulkan GPU with Graphics + Present queue support.");
    return false;
}

void VkContext::QueryCapabilities(VkPhysicalDevice physDevice) {
    VkPhysicalDeviceProperties props{};
    vkGetPhysicalDeviceProperties(physDevice, &props);

    std::strncpy(m_caps.deviceName, props.deviceName, VK_MAX_PHYSICAL_DEVICE_NAME_SIZE - 1);
    m_caps.deviceName[VK_MAX_PHYSICAL_DEVICE_NAME_SIZE - 1] = '\0';
    m_caps.vendorId = props.vendorID;
    m_caps.vendorName = ResolveVendorName(props.vendorID);
    m_caps.driverVersion = props.driverVersion;
    m_caps.apiVersion = props.apiVersion;
    m_caps.supportsVulkan13 = (props.apiVersion >= VK_API_VERSION_1_3);
    m_caps.maxColorAttachments = props.limits.maxColorAttachments;
    m_caps.maxInputAttachments = props.limits.maxPerStageDescriptorInputAttachments;
    m_caps.maxPushConstantsSize = props.limits.maxPushConstantsSize;

    // Check memory types for TBDR LAZILY_ALLOCATED_BIT (on-chip tile memory G-Buffer)
    VkPhysicalDeviceMemoryProperties memProps{};
    vkGetPhysicalDeviceMemoryProperties(physDevice, &memProps);
    m_caps.supportsLazyAllocation = false;
    for (u32 i = 0; i < memProps.memoryTypeCount; ++i) {
        if ((memProps.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT) != 0) {
            m_caps.supportsLazyAllocation = true;
            break;
        }
    }

    m_caps.isLikelyTBDR = m_caps.supportsLazyAllocation ||
                          props.vendorID == 0x5143 ||  // Adreno
                          props.vendorID == 0x13B5 ||  // Mali / Immortalis
                          props.vendorID == 0x1010;    // PowerVR

    // Query device extensions
    u32 extCount = 0;
    vkEnumerateDeviceExtensionProperties(physDevice, nullptr, &extCount, nullptr);
    std::vector<VkExtensionProperties> extensions(extCount);
    vkEnumerateDeviceExtensionProperties(physDevice, nullptr, &extCount, extensions.data());

    const bool hasVrsExt = HasExtension(extensions, VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME);
    const bool hasRayQueryExt =
        HasExtension(extensions, VK_KHR_RAY_QUERY_EXTENSION_NAME) &&
        HasExtension(extensions, VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME) &&
        HasExtension(extensions, VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME);

    // Query extended Vulkan 1.2/1.3 + VRS + RayQuery feature structs
    VkPhysicalDeviceFeatures2 features2{};
    features2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;

    VkPhysicalDeviceVulkan12Features vk12Features{};
    vk12Features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;

    VkPhysicalDeviceFragmentShadingRateFeaturesKHR vrsFeatures{};
    vrsFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_FEATURES_KHR;

    VkPhysicalDeviceRayQueryFeaturesKHR rayQueryFeatures{};
    rayQueryFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR;

    void** tail = &features2.pNext;
    if (props.apiVersion >= VK_API_VERSION_1_2) {
        *tail = &vk12Features;
        tail = &vk12Features.pNext;
    }
    if (hasVrsExt) {
        *tail = &vrsFeatures;
        tail = &vrsFeatures.pNext;
    }
    if (hasRayQueryExt) {
        *tail = &rayQueryFeatures;
        tail = &rayQueryFeatures.pNext;
    }

    if (vkGetPhysicalDeviceFeatures2 != nullptr) {
        vkGetPhysicalDeviceFeatures2(physDevice, &features2);
        m_caps.supportsASTC_LDR = (features2.features.textureCompressionASTC_LDR == VK_TRUE);
        m_caps.supportsFloat16 = (vk12Features.shaderFloat16 == VK_TRUE);
        m_caps.supportsPipelineVRS = (vrsFeatures.pipelineFragmentShadingRate == VK_TRUE);
        m_caps.supportsAttachmentVRS = (vrsFeatures.attachmentFragmentShadingRate == VK_TRUE);
        m_caps.supportsVRS = hasVrsExt && (m_caps.supportsPipelineVRS || m_caps.supportsAttachmentVRS);
        m_caps.supportsRayQuery = hasRayQueryExt && (rayQueryFeatures.rayQuery == VK_TRUE);
    } else {
        VkPhysicalDeviceFeatures basicFeatures{};
        vkGetPhysicalDeviceFeatures(physDevice, &basicFeatures);
        m_caps.supportsASTC_LDR = (basicFeatures.textureCompressionASTC_LDR == VK_TRUE);
    }
}

void VkContext::LogCapabilities() const {
    const u32 major = VK_API_VERSION_MAJOR(m_caps.apiVersion);
    const u32 minor = VK_API_VERSION_MINOR(m_caps.apiVersion);
    const u32 patch = VK_API_VERSION_PATCH(m_caps.apiVersion);

    HM_LOGI("============================================================");
    HM_LOGI(" Horizon-M Vulkan Hardware Capabilities Report");
    HM_LOGI("------------------------------------------------------------");
    HM_LOGI(" GPU Device         : %s", m_caps.deviceName);
    HM_LOGI(" GPU Vendor         : %s (0x%04X)", m_caps.vendorName, m_caps.vendorId);
    HM_LOGI(" Vulkan API Version : %u.%u.%u (Vulkan 1.3: %s)",
            major, minor, patch, m_caps.supportsVulkan13 ? "YES" : "NO");
    HM_LOGI(" Driver Version     : 0x%08X", m_caps.driverVersion);
    HM_LOGI(" TBDR Architecture  : %s (Lazily Allocated Tile Memory: %s)",
            m_caps.isLikelyTBDR ? "YES" : "NO",
            m_caps.supportsLazyAllocation ? "SUPPORTED" : "NOT REPORTED");
    HM_LOGI(" Subpass Limits     : MaxColorAttachments=%u, MaxInputAttachments=%u",
            m_caps.maxColorAttachments, m_caps.maxInputAttachments);
    HM_LOGI(" FP16 / ASTC LDR    : shaderFloat16=%s, ASTC_LDR=%s",
            m_caps.supportsFloat16 ? "YES" : "NO",
            m_caps.supportsASTC_LDR ? "YES" : "NO");
    HM_LOGI(" Hardware VRS       : %s (Pipeline=%s, Attachment=%s)",
            m_caps.supportsVRS ? "SUPPORTED" : "UNAVAILABLE",
            m_caps.supportsPipelineVRS ? "YES" : "NO",
            m_caps.supportsAttachmentVRS ? "YES" : "NO");
    HM_LOGI(" Hardware Ray Query : %s",
            m_caps.supportsRayQuery ? "SUPPORTED (Ultra Tier Ready)" : "UNAVAILABLE");
    HM_LOGI(" Active Profile     : %s (Scale=%.2fx DRS=%s, Target=%.0f FPS, FG=%s, VRS=%s, RQ=%s, Present=%s)",
            m_profile.name,
            m_profile.internalResolutionScale,
            m_profile.enableDynamicResolution ? "ON" : "OFF",
            m_profile.targetFps,
            (m_profile.frameGenMode != FrameGenMode::Disabled) ? "MV60to120" : "OFF",
            m_profile.enablePipelineVRS ? "ON" : "OFF",
            m_profile.enableRayQueryReflections ? "ON" : "OFF",
            m_profile.preferFifoPresent ? "FIFO" : "MAILBOX");
    HM_LOGI("============================================================");
}

bool VkContext::CreateLogicalDevice() {
    const f32 queuePriority = 1.0f;
    VkDeviceQueueCreateInfo queueInfo{};
    queueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queueInfo.queueFamilyIndex = m_graphicsQueueFamily;
    queueInfo.queueCount = 1;
    queueInfo.pQueuePriorities = &queuePriority;

    const char* deviceExtensions[] = {
        VK_KHR_SWAPCHAIN_EXTENSION_NAME,
    };

    VkPhysicalDeviceFeatures enabledFeatures{};
    if (m_caps.supportsASTC_LDR) {
        enabledFeatures.textureCompressionASTC_LDR = VK_TRUE;
    }

    VkDeviceCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    createInfo.queueCreateInfoCount = 1;
    createInfo.pQueueCreateInfos = &queueInfo;
    createInfo.enabledExtensionCount = static_cast<u32>(std::size(deviceExtensions));
    createInfo.ppEnabledExtensionNames = deviceExtensions;
    createInfo.pEnabledFeatures = &enabledFeatures;

    VkResult res = vkCreateDevice(m_physicalDevice, &createInfo, nullptr, &m_device);
    if (res != VK_SUCCESS) {
        HM_LOGE("vkCreateDevice failed (VkResult=%d).", static_cast<int>(res));
        return false;
    }

    // Load device-level pointers directly to eliminate Vulkan loader dispatch overhead
    volkLoadDevice(m_device);
    vkGetDeviceQueue(m_device, m_graphicsQueueFamily, 0, &m_graphicsQueue);
    return true;
}

bool VkContext::CreateAllocator() {
    VmaVulkanFunctions vmaFunctions{};
    vmaFunctions.vkGetInstanceProcAddr = vkGetInstanceProcAddr;
    vmaFunctions.vkGetDeviceProcAddr = vkGetDeviceProcAddr;

    VmaAllocatorCreateInfo allocInfo{};
    allocInfo.vulkanApiVersion = m_caps.supportsVulkan13 ? VK_API_VERSION_1_3 : m_caps.apiVersion;
    allocInfo.physicalDevice = m_physicalDevice;
    allocInfo.device = m_device;
    allocInfo.instance = m_instance;
    allocInfo.pVulkanFunctions = &vmaFunctions;

    VkResult res = vmaCreateAllocator(&allocInfo, &m_allocator);
    if (res != VK_SUCCESS) {
        HM_LOGE("vmaCreateAllocator failed (VkResult=%d).", static_cast<int>(res));
        return false;
    }
    return true;
}

bool VkContext::CreatePipelineCache() {
    std::vector<u8> cachedData;
    if (m_pipelineCachePath[0] != '\0') {
        FILE* file = std::fopen(m_pipelineCachePath, "rb");
        if (file != nullptr) {
            if (std::fseek(file, 0, SEEK_END) == 0) {
                const long size = std::ftell(file);
                if (size > 0 && std::fseek(file, 0, SEEK_SET) == 0) {
                    cachedData.resize(static_cast<usize>(size));
                    const usize bytesRead = std::fread(cachedData.data(), 1, cachedData.size(), file);
                    if (bytesRead != cachedData.size()) {
                        cachedData.clear();
                    }
                }
            }
            std::fclose(file);
        }
    }

    VkPipelineCacheCreateInfo cacheInfo{};
    cacheInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO;
    cacheInfo.initialDataSize = cachedData.size();
    cacheInfo.pInitialData = cachedData.empty() ? nullptr : cachedData.data();

    VkResult res = vkCreatePipelineCache(m_device, &cacheInfo, nullptr, &m_pipelineCache);
    if (res != VK_SUCCESS) {
        HM_LOGW("vkCreatePipelineCache failed (VkResult=%d); continuing without cache.",
                static_cast<int>(res));
        m_pipelineCache = VK_NULL_HANDLE;
        return true;
    }

    if (!cachedData.empty()) {
        HM_LOGI("Loaded VkPipelineCache (%zu bytes) from disk.", cachedData.size());
    }
    return true;
}

void VkContext::SavePipelineCache() const {
    if (m_device == VK_NULL_HANDLE || m_pipelineCache == VK_NULL_HANDLE ||
        m_pipelineCachePath[0] == '\0') {
        return;
    }

    usize dataSize = 0;
    if (vkGetPipelineCacheData(m_device, m_pipelineCache, &dataSize, nullptr) != VK_SUCCESS ||
        dataSize == 0) {
        return;
    }

    std::vector<u8> data(dataSize);
    if (vkGetPipelineCacheData(m_device, m_pipelineCache, &dataSize, data.data()) != VK_SUCCESS) {
        return;
    }

    FILE* file = std::fopen(m_pipelineCachePath, "wb");
    if (file != nullptr) {
        std::fwrite(data.data(), 1, dataSize, file);
        std::fclose(file);
        HM_LOGI("Persisted VkPipelineCache (%zu bytes) to disk.", dataSize);
    }
}

bool VkContext::CreateSwapchain() {
    VkSurfaceCapabilitiesKHR surfaceCaps{};
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(m_physicalDevice, m_surface, &surfaceCaps);

    u32 formatCount = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(m_physicalDevice, m_surface, &formatCount, nullptr);
    std::vector<VkSurfaceFormatKHR> formats(formatCount);
    vkGetPhysicalDeviceSurfaceFormatsKHR(m_physicalDevice, m_surface, &formatCount, formats.data());

    VkSurfaceFormatKHR chosenFormat = formats[0];
    for (const auto& fmt : formats) {
        if (fmt.format == VK_FORMAT_R8G8B8A8_SRGB &&
            fmt.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            chosenFormat = fmt;
            break;
        }
        if (fmt.format == VK_FORMAT_R8G8B8A8_UNORM &&
            fmt.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            chosenFormat = fmt;
        }
    }

    u32 presentModeCount = 0;
    vkGetPhysicalDeviceSurfacePresentModesKHR(m_physicalDevice, m_surface, &presentModeCount, nullptr);
    std::vector<VkPresentModeKHR> presentModes(presentModeCount);
    vkGetPhysicalDeviceSurfacePresentModesKHR(
        m_physicalDevice, m_surface, &presentModeCount, presentModes.data());

    // Deterministic present mode: FIFO for thermal-safe gameplay pacing; MAILBOX only for uncapped benchmarks
    VkPresentModeKHR chosenPresentMode = VK_PRESENT_MODE_FIFO_KHR;
    if (!m_profile.preferFifoPresent) {
        for (VkPresentModeKHR mode : presentModes) {
            if (mode == VK_PRESENT_MODE_MAILBOX_KHR) {
                chosenPresentMode = VK_PRESENT_MODE_MAILBOX_KHR;
                break;
            }
        }
    }

    VkExtent2D extent = surfaceCaps.currentExtent;
    if (extent.width == UINT32_MAX || extent.width == 0 || extent.height == 0) {
        const i32 winW = ANativeWindow_getWidth(m_window);
        const i32 winH = ANativeWindow_getHeight(m_window);
        extent.width = std::clamp(static_cast<u32>(winW),
                                  surfaceCaps.minImageExtent.width,
                                  surfaceCaps.maxImageExtent.width);
        extent.height = std::clamp(static_cast<u32>(winH),
                                   surfaceCaps.minImageExtent.height,
                                   surfaceCaps.maxImageExtent.height);
    }

    u32 desiredImages = std::max(3u, surfaceCaps.minImageCount);
    if (surfaceCaps.maxImageCount > 0 && desiredImages > surfaceCaps.maxImageCount) {
        desiredImages = surfaceCaps.maxImageCount;
    }
    desiredImages = std::min(desiredImages, kMaxSwapchainImages);

    // Choose opaque composite alpha supported by Android SurfaceFlinger
    VkCompositeAlphaFlagBitsKHR compositeAlpha = VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
    if ((surfaceCaps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR) != 0) {
        compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    }

    m_preTransform = surfaceCaps.currentTransform;

    VkSwapchainCreateInfoKHR createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    createInfo.surface = m_surface;
    createInfo.minImageCount = desiredImages;
    createInfo.imageFormat = chosenFormat.format;
    createInfo.imageColorSpace = chosenFormat.colorSpace;
    createInfo.imageExtent = extent;
    createInfo.imageArrayLayers = 1;
    createInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    createInfo.preTransform = m_preTransform;
    createInfo.compositeAlpha = compositeAlpha;
    createInfo.presentMode = chosenPresentMode;
    createInfo.clipped = VK_TRUE;

    VkResult res = vkCreateSwapchainKHR(m_device, &createInfo, nullptr, &m_swapchain);
    if (res != VK_SUCCESS) {
        HM_LOGE("vkCreateSwapchainKHR failed (VkResult=%d).", static_cast<int>(res));
        return false;
    }

    m_swapchainFormat = chosenFormat.format;
    m_swapchainExtent = extent;

    u32 actualCount = 0;
    vkGetSwapchainImagesKHR(m_device, m_swapchain, &actualCount, nullptr);
    m_swapchainImageCount = std::min(actualCount, kMaxSwapchainImages);
    vkGetSwapchainImagesKHR(m_device, m_swapchain, &m_swapchainImageCount, m_swapchainImages.data());

    VkSemaphoreCreateInfo semInfo{};
    semInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

    for (u32 i = 0; i < m_swapchainImageCount; ++i) {
        VkImageViewCreateInfo viewInfo{};
        viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        viewInfo.image = m_swapchainImages[i];
        viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        viewInfo.format = m_swapchainFormat;
        viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        viewInfo.subresourceRange.baseMipLevel = 0;
        viewInfo.subresourceRange.levelCount = 1;
        viewInfo.subresourceRange.baseArrayLayer = 0;
        viewInfo.subresourceRange.layerCount = 1;

        if (vkCreateImageView(m_device, &viewInfo, nullptr, &m_swapchainImageViews[i]) != VK_SUCCESS) {
            HM_LOGE("vkCreateImageView failed for swapchain image %u.", i);
            return false;
        }

        if (vkCreateSemaphore(m_device, &semInfo, nullptr, &m_renderFinishedSemaphores[i]) != VK_SUCCESS) {
            HM_LOGE("vkCreateSemaphore failed for swapchain image %u.", i);
            return false;
        }
    }

    return true;
}

void VkContext::DestroySwapchain() {
    for (u32 i = 0; i < m_swapchainImageCount; ++i) {
        if (m_renderFinishedSemaphores[i] != VK_NULL_HANDLE) {
            vkDestroySemaphore(m_device, m_renderFinishedSemaphores[i], nullptr);
            m_renderFinishedSemaphores[i] = VK_NULL_HANDLE;
        }
        if (m_swapchainImageViews[i] != VK_NULL_HANDLE) {
            vkDestroyImageView(m_device, m_swapchainImageViews[i], nullptr);
            m_swapchainImageViews[i] = VK_NULL_HANDLE;
        }
        m_swapchainImages[i] = VK_NULL_HANDLE;
    }
    m_swapchainImageCount = 0;

    if (m_swapchain != VK_NULL_HANDLE) {
        vkDestroySwapchainKHR(m_device, m_swapchain, nullptr);
        m_swapchain = VK_NULL_HANDLE;
    }
}

bool VkContext::RecreateSwapchain() {
    if (!m_window || m_surface == VK_NULL_HANDLE) {
        return false;
    }

    vkDeviceWaitIdle(m_device);
    DestroyFramebuffers();
    DestroySwapchain();

    if (!CreateSwapchain()) {
        return false;
    }
    return CreateFramebuffers();
}

bool VkContext::CreateRenderPass() {
    VkAttachmentDescription colorAttachment{};
    colorAttachment.format = m_swapchainFormat;
    colorAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
    colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    colorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    colorAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    colorAttachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    VkAttachmentReference colorRef{};
    colorRef.attachment = 0;
    colorRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &colorRef;

    VkSubpassDependency dependency{};
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
    dependency.dstSubpass = 0;
    dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.srcAccessMask = 0;
    dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    VkRenderPassCreateInfo rpInfo{};
    rpInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    rpInfo.attachmentCount = 1;
    rpInfo.pAttachments = &colorAttachment;
    rpInfo.subpassCount = 1;
    rpInfo.pSubpasses = &subpass;
    rpInfo.dependencyCount = 1;
    rpInfo.pDependencies = &dependency;

    VkResult res = vkCreateRenderPass(m_device, &rpInfo, nullptr, &m_renderPass);
    if (res != VK_SUCCESS) {
        HM_LOGE("vkCreateRenderPass failed (VkResult=%d).", static_cast<int>(res));
        return false;
    }
    return true;
}

bool VkContext::CreateFramebuffers() {
    for (u32 i = 0; i < m_swapchainImageCount; ++i) {
        VkFramebufferCreateInfo fbInfo{};
        fbInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        fbInfo.renderPass = m_renderPass;
        fbInfo.attachmentCount = 1;
        fbInfo.pAttachments = &m_swapchainImageViews[i];
        fbInfo.width = m_swapchainExtent.width;
        fbInfo.height = m_swapchainExtent.height;
        fbInfo.layers = 1;

        if (vkCreateFramebuffer(m_device, &fbInfo, nullptr, &m_framebuffers[i]) != VK_SUCCESS) {
            HM_LOGE("vkCreateFramebuffer failed for image %u.", i);
            return false;
        }
    }
    return true;
}

void VkContext::DestroyFramebuffers() {
    for (u32 i = 0; i < kMaxSwapchainImages; ++i) {
        if (m_framebuffers[i] != VK_NULL_HANDLE) {
            vkDestroyFramebuffer(m_device, m_framebuffers[i], nullptr);
            m_framebuffers[i] = VK_NULL_HANDLE;
        }
    }
}

VkShaderModule VkContext::LoadShaderModuleFromAsset(const char* assetPath) const {
    AAsset* asset = AAssetManager_open(m_assetManager, assetPath, AASSET_MODE_BUFFER);
    if (!asset) {
        HM_LOGE("Failed to open compiled SPIR-V shader asset: %s", assetPath);
        return VK_NULL_HANDLE;
    }

    const off_t length = AAsset_getLength(asset);
    if (length <= 0 || (length % 4) != 0) {
        HM_LOGE("Invalid SPIR-V shader size (%ld bytes) for %s",
                static_cast<long>(length), assetPath);
        AAsset_close(asset);
        return VK_NULL_HANDLE;
    }

    std::vector<u32> code(static_cast<usize>(length) / sizeof(u32));
    const int bytesRead = AAsset_read(asset, code.data(), static_cast<usize>(length));
    AAsset_close(asset);

    if (bytesRead != length) {
        HM_LOGE("Short read on SPIR-V shader asset: %s", assetPath);
        return VK_NULL_HANDLE;
    }

    VkShaderModuleCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    createInfo.codeSize = code.size() * sizeof(u32);
    createInfo.pCode = code.data();

    VkShaderModule module = VK_NULL_HANDLE;
    if (vkCreateShaderModule(m_device, &createInfo, nullptr, &module) != VK_SUCCESS) {
        HM_LOGE("vkCreateShaderModule failed for %s", assetPath);
        return VK_NULL_HANDLE;
    }
    return module;
}

bool VkContext::CreateTestPipeline() {
    VkShaderModule vertModule = LoadShaderModuleFromAsset("shaders/test_triangle.vert.spv");
    VkShaderModule fragModule = LoadShaderModuleFromAsset("shaders/test_triangle.frag.spv");
    if (vertModule == VK_NULL_HANDLE || fragModule == VK_NULL_HANDLE) {
        if (vertModule != VK_NULL_HANDLE) vkDestroyShaderModule(m_device, vertModule, nullptr);
        if (fragModule != VK_NULL_HANDLE) vkDestroyShaderModule(m_device, fragModule, nullptr);
        return false;
    }

    VkPipelineShaderStageCreateInfo stages[2]{};
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vertModule;
    stages[0].pName = "main";

    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = fragModule;
    stages[1].pName = "main";

    VkPipelineVertexInputStateCreateInfo vertexInput{};
    vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

    VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
    inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    VkPipelineViewportStateCreateInfo viewportState{};
    viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewportState.viewportCount = 1;
    viewportState.scissorCount = 1;

    VkPipelineRasterizationStateCreateInfo rasterizer{};
    rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
    rasterizer.cullMode = VK_CULL_MODE_NONE;
    rasterizer.frontFace = VK_FRONT_FACE_CLOCKWISE;
    rasterizer.lineWidth = 1.0f;

    VkPipelineMultisampleStateCreateInfo multisampling{};
    multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineColorBlendAttachmentState blendAttachment{};
    blendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                     VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    blendAttachment.blendEnable = VK_FALSE;

    VkPipelineColorBlendStateCreateInfo colorBlending{};
    colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    colorBlending.attachmentCount = 1;
    colorBlending.pAttachments = &blendAttachment;

    const VkDynamicState dynamicStates[] = {
        VK_DYNAMIC_STATE_VIEWPORT,
        VK_DYNAMIC_STATE_SCISSOR,
    };

    VkPipelineDynamicStateCreateInfo dynamicState{};
    dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamicState.dynamicStateCount = static_cast<u32>(std::size(dynamicStates));
    dynamicState.pDynamicStates = dynamicStates;

    VkPushConstantRange pushRange{};
    pushRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    pushRange.offset = 0;
    pushRange.size = sizeof(FramePushConstants);

    VkPipelineLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    layoutInfo.pushConstantRangeCount = 1;
    layoutInfo.pPushConstantRanges = &pushRange;

    if (vkCreatePipelineLayout(m_device, &layoutInfo, nullptr, &m_pipelineLayout) != VK_SUCCESS) {
        HM_LOGE("vkCreatePipelineLayout failed.");
        vkDestroyShaderModule(m_device, vertModule, nullptr);
        vkDestroyShaderModule(m_device, fragModule, nullptr);
        return false;
    }

    VkGraphicsPipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pipelineInfo.stageCount = 2;
    pipelineInfo.pStages = stages;
    pipelineInfo.pVertexInputState = &vertexInput;
    pipelineInfo.pInputAssemblyState = &inputAssembly;
    pipelineInfo.pViewportState = &viewportState;
    pipelineInfo.pRasterizationState = &rasterizer;
    pipelineInfo.pMultisampleState = &multisampling;
    pipelineInfo.pColorBlendState = &colorBlending;
    pipelineInfo.pDynamicState = &dynamicState;
    pipelineInfo.layout = m_pipelineLayout;
    pipelineInfo.renderPass = m_renderPass;
    pipelineInfo.subpass = 0;

    VkResult res = vkCreateGraphicsPipelines(
        m_device, m_pipelineCache, 1, &pipelineInfo, nullptr, &m_testPipeline);

    vkDestroyShaderModule(m_device, vertModule, nullptr);
    vkDestroyShaderModule(m_device, fragModule, nullptr);

    if (res != VK_SUCCESS) {
        HM_LOGE("vkCreateGraphicsPipelines failed (VkResult=%d).", static_cast<int>(res));
        return false;
    }
    return true;
}

void VkContext::DestroyTestPipeline() {
    if (m_testPipeline != VK_NULL_HANDLE) {
        vkDestroyPipeline(m_device, m_testPipeline, nullptr);
        m_testPipeline = VK_NULL_HANDLE;
    }
    if (m_pipelineLayout != VK_NULL_HANDLE) {
        vkDestroyPipelineLayout(m_device, m_pipelineLayout, nullptr);
        m_pipelineLayout = VK_NULL_HANDLE;
    }
}

bool VkContext::CreateFrameSyncObjects() {
    VkCommandPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
    poolInfo.queueFamilyIndex = m_graphicsQueueFamily;

    VkSemaphoreCreateInfo semInfo{};
    semInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

    VkFenceCreateInfo fenceInfo{};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

    for (u32 i = 0; i < kMaxFramesInFlight; ++i) {
        if (vkCreateCommandPool(m_device, &poolInfo, nullptr, &m_frames[i].commandPool) != VK_SUCCESS) {
            return false;
        }

        VkCommandBufferAllocateInfo allocInfo{};
        allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        allocInfo.commandPool = m_frames[i].commandPool;
        allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocInfo.commandBufferCount = 1;

        if (vkAllocateCommandBuffers(m_device, &allocInfo, &m_frames[i].commandBuffer) != VK_SUCCESS) {
            return false;
        }

        if (vkCreateSemaphore(m_device, &semInfo, nullptr, &m_frames[i].imageAvailableSemaphore) != VK_SUCCESS ||
            vkCreateFence(m_device, &fenceInfo, nullptr, &m_frames[i].inFlightFence) != VK_SUCCESS) {
            return false;
        }
    }

    return true;
}

void VkContext::DestroyFrameSyncObjects() {
    for (u32 i = 0; i < kMaxFramesInFlight; ++i) {
        if (m_frames[i].inFlightFence != VK_NULL_HANDLE) {
            vkDestroyFence(m_device, m_frames[i].inFlightFence, nullptr);
            m_frames[i].inFlightFence = VK_NULL_HANDLE;
        }
        if (m_frames[i].imageAvailableSemaphore != VK_NULL_HANDLE) {
            vkDestroySemaphore(m_device, m_frames[i].imageAvailableSemaphore, nullptr);
            m_frames[i].imageAvailableSemaphore = VK_NULL_HANDLE;
        }
        if (m_frames[i].commandPool != VK_NULL_HANDLE) {
            vkDestroyCommandPool(m_device, m_frames[i].commandPool, nullptr);
            m_frames[i].commandPool = VK_NULL_HANDLE;
            m_frames[i].commandBuffer = VK_NULL_HANDLE;
        }
    }
}

bool VkContext::RenderFrame(f32 elapsedSeconds) {
    if (!IsReady()) {
        return false;
    }

    FrameSync& frame = m_frames[m_currentFrame];
    vkWaitForFences(m_device, 1, &frame.inFlightFence, VK_TRUE, UINT64_MAX);

    u32 imageIndex = 0;
    VkResult acquireRes = vkAcquireNextImageKHR(
        m_device, m_swapchain, UINT64_MAX, frame.imageAvailableSemaphore, VK_NULL_HANDLE, &imageIndex);

    if (acquireRes == VK_ERROR_OUT_OF_DATE_KHR) {
        RecreateSwapchain();
        return true;
    }
    if (acquireRes != VK_SUCCESS && acquireRes != VK_SUBOPTIMAL_KHR) {
        HM_LOGE("vkAcquireNextImageKHR failed (VkResult=%d).", static_cast<int>(acquireRes));
        return false;
    }

    vkResetFences(m_device, 1, &frame.inFlightFence);
    vkResetCommandPool(m_device, frame.commandPool, 0);

    VkCommandBuffer cmd = frame.commandBuffer;

    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(cmd, &beginInfo);

    // Subtle twilight-to-midnight horizon pulse on clear color
    const f32 wave = 0.5f + 0.5f * std::sin(elapsedSeconds * 0.9f);
    VkClearValue clearColor{};
    clearColor.color = {{0.04f + 0.04f * wave, 0.06f + 0.05f * wave, 0.12f + 0.08f * wave, 1.0f}};

    VkRenderPassBeginInfo rpBegin{};
    rpBegin.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    rpBegin.renderPass = m_renderPass;
    rpBegin.framebuffer = m_framebuffers[imageIndex];
    rpBegin.renderArea.offset = {0, 0};
    rpBegin.renderArea.extent = m_swapchainExtent;
    rpBegin.clearValueCount = 1;
    rpBegin.pClearValues = &clearColor;

    vkCmdBeginRenderPass(cmd, &rpBegin, VK_SUBPASS_CONTENTS_INLINE);

    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_testPipeline);

    VkViewport viewport{};
    viewport.x = 0.0f;
    viewport.y = 0.0f;
    viewport.width = static_cast<f32>(m_swapchainExtent.width);
    viewport.height = static_cast<f32>(m_swapchainExtent.height);
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;
    vkCmdSetViewport(cmd, 0, 1, &viewport);

    VkRect2D scissor{};
    scissor.offset = {0, 0};
    scissor.extent = m_swapchainExtent;
    vkCmdSetScissor(cmd, 0, 1, &scissor);

    const f32 aspect = (m_swapchainExtent.height > 0)
                           ? (static_cast<f32>(m_swapchainExtent.width) /
                              static_cast<f32>(m_swapchainExtent.height))
                           : 1.0f;

    const FramePushConstants pc{elapsedSeconds, aspect, 0.0f, 0.0f};
    vkCmdPushConstants(cmd, m_pipelineLayout,
                       VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
                       0, sizeof(FramePushConstants), &pc);

    vkCmdDraw(cmd, 3, 1, 0, 0);

    vkCmdEndRenderPass(cmd);
    vkEndCommandBuffer(cmd);

    const VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSemaphore renderFinished = m_renderFinishedSemaphores[imageIndex];

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.waitSemaphoreCount = 1;
    submitInfo.pWaitSemaphores = &frame.imageAvailableSemaphore;
    submitInfo.pWaitDstStageMask = &waitStage;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &cmd;
    submitInfo.signalSemaphoreCount = 1;
    submitInfo.pSignalSemaphores = &renderFinished;

    VkResult submitRes = vkQueueSubmit(m_graphicsQueue, 1, &submitInfo, frame.inFlightFence);
    if (submitRes != VK_SUCCESS) {
        HM_LOGE("vkQueueSubmit failed (VkResult=%d).", static_cast<int>(submitRes));
        return false;
    }

    VkPresentInfoKHR presentInfo{};
    presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    presentInfo.waitSemaphoreCount = 1;
    presentInfo.pWaitSemaphores = &renderFinished;
    presentInfo.swapchainCount = 1;
    presentInfo.pSwapchains = &m_swapchain;
    presentInfo.pImageIndices = &imageIndex;

    VkResult presentRes = vkQueuePresentKHR(m_graphicsQueue, &presentInfo);
    if (presentRes == VK_ERROR_OUT_OF_DATE_KHR || presentRes == VK_SUBOPTIMAL_KHR) {
        RecreateSwapchain();
    } else if (presentRes != VK_SUCCESS) {
        HM_LOGE("vkQueuePresentKHR failed (VkResult=%d).", static_cast<int>(presentRes));
        return false;
    }

    m_currentFrame = (m_currentFrame + 1) % kMaxFramesInFlight;
    return true;
}

}  // namespace hm::rhi
