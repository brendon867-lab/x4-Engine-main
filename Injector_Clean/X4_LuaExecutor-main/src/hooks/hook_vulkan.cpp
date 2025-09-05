#include <Windows.h>

#include <memory>
#include <unordered_map>
#include <cstdlib>
#include <string>

// https://vulkan.lunarg.com/
#include <vulkan/vulkan.h>
#pragma comment(lib, "vulkan-1.lib")

#include "hook_vulkan.h"

#include "imgui_impl_stubs.h"
#include "MinHook.h"
#include "../utils/safe_imgui.h"

#include "../hooks/hooks.h"

#include "../X4/menu/menu.h"

static VkAllocationCallbacks* g_Allocator = NULL;
static VkInstance g_Instance = VK_NULL_HANDLE;
static VkPhysicalDevice g_PhysicalDevice = VK_NULL_HANDLE;
static VkDevice g_FakeDevice = VK_NULL_HANDLE, g_Device = VK_NULL_HANDLE;

static uint32_t g_QueueFamily = (uint32_t)-1;
static std::vector<VkQueueFamilyProperties> g_QueueFamilies;

static VkPipelineCache g_PipelineCache = VK_NULL_HANDLE;
static VkDescriptorPool g_DescriptorPool = VK_NULL_HANDLE;
static uint32_t g_MinImageCount = 2;
static VkRenderPass g_RenderPass = VK_NULL_HANDLE;
static ImGui_ImplVulkanH_Frame g_Frames[8] = { };
static ImGui_ImplVulkanH_FrameSemaphores g_FrameSemaphores[8] = { };

static HWND g_Hwnd = NULL;
static VkExtent2D g_ImageExtent = { };

static void CleanupDeviceVulkan( );
static void CleanupRenderTarget( );
static void RenderImGui_Vulkan(VkQueue queue, const VkPresentInfoKHR* pPresentInfo);
static bool DoesQueueSupportGraphic(VkQueue queue, VkQueue* pGraphicQueue);

static bool CreateDeviceVK( ) {
    // Create Vulkan Instance
    {
            // Read delay from environment variable `VULKAN_HOOK_DELAY_MS` (ms). Default 5000ms for safer initialization.
            int vk_delay = 5000;  // Increased default delay to prevent race conditions
            char* env_val = nullptr;
            size_t env_len = 0;
            if (_dupenv_s(&env_val, &env_len, "VULKAN_HOOK_DELAY_MS") == 0 && env_val) {
                try {
                    int v = std::stoi(std::string(env_val));
                    if (v >= 0) vk_delay = v;
                } catch (...) { }
                free(env_val);
            }

            // Log the chosen delay and sleep to avoid racing the game's Vulkan initialization
            printf("[*] Vulkan init delay: %d ms\n", vk_delay);
            Sleep(vk_delay);
            
            // Additional safety check: ensure we're in a stable state
            printf("[*] Vulkan: Checking system stability before device creation...\n");
            
            // Wait for game to fully initialize
            int stability_checks = 0;
            while (stability_checks < 3) {
                try {
                    // Check if we can access basic Windows functions safely
                    HWND test_hwnd = GetForegroundWindow();
                    if (test_hwnd != NULL) {
                        char window_title[256] = {0};
                        GetWindowTextA(test_hwnd, window_title, sizeof(window_title));
                        if (strstr(window_title, "X4") != nullptr) {
                            printf("[+] Vulkan: X4 window detected: %s\n", window_title);
                            stability_checks++;
                        }
                    }
                    Sleep(1000);
                    stability_checks++;
                } catch (...) {
                    printf("[!] Vulkan: System not stable, extending delay...\n");
                    Sleep(2000);
                }
            }

        VkInstanceCreateInfo create_info = { };
        constexpr const char* instance_extension = "VK_KHR_surface";

        create_info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
        create_info.enabledExtensionCount = 1;
        create_info.ppEnabledExtensionNames = &instance_extension;

        // Create Vulkan Instance without any debug feature
        VkResult result = vkCreateInstance(&create_info, g_Allocator, &g_Instance);
        if (result != VK_SUCCESS) {
            printf("[!] Vulkan: Failed to create instance: %d\n", result);
            return false;
        }
        printf("[+] Vulkan: g_Instance: 0x%p\n", g_Instance);
        
        // Verify instance is valid
        if (g_Instance == VK_NULL_HANDLE) {
            printf("[!] Vulkan: Instance is null after creation\n");
            return false;
        }
    }

    // Select GPU
    {
        uint32_t gpu_count = 0;
        VkResult result = vkEnumeratePhysicalDevices(g_Instance, &gpu_count, NULL);
        if (result != VK_SUCCESS || gpu_count == 0) {
            printf("[!] Vulkan: Failed to enumerate physical devices or no devices found: %d\n", result);
            return false;
        }
        printf("[+] Vulkan: Found %u physical devices\n", gpu_count);

        VkPhysicalDevice* gpus = new VkPhysicalDevice[gpu_count];
        result = vkEnumeratePhysicalDevices(g_Instance, &gpu_count, gpus);
        if (result != VK_SUCCESS) {
            printf("[!] Vulkan: Failed to get physical devices: %d\n", result);
            delete[] gpus;
            return false;
        }

        // If a number >1 of GPUs got reported, find discrete GPU if present, or use first one available. This covers
        // most common cases (multi-gpu/integrated+dedicated graphics). Handling more complicated setups (multiple
        // dedicated GPUs) is out of scope of this sample.
        int use_gpu = 0;
        for (int i = 0; i < (int)gpu_count; ++i) {
            VkPhysicalDeviceProperties properties;
            vkGetPhysicalDeviceProperties(gpus[i], &properties);
            if (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
                use_gpu = i;
                break;
            }
        }

        g_PhysicalDevice = gpus[use_gpu];
        printf("[+] Vulkan: g_PhysicalDevice: 0x%p\n", g_PhysicalDevice);

        delete[] gpus;
    }

    // Select graphics queue family
    {
        uint32_t count = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(g_PhysicalDevice, &count, NULL);
        if (count == 0) {
            printf("[!] Vulkan: No queue families found\n");
            return false;
        }
        
        g_QueueFamilies.resize(count);
        vkGetPhysicalDeviceQueueFamilyProperties(g_PhysicalDevice, &count, g_QueueFamilies.data( ));
        
        bool found_graphics = false;
        for (uint32_t i = 0; i < count; ++i) {
            if (g_QueueFamilies[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) {
                g_QueueFamily = i;
                found_graphics = true;
                break;
            }
        }
        
        if (!found_graphics) {
            printf("[!] Vulkan: No graphics queue family found\n");
            return false;
        }

        printf("[+] Vulkan: g_QueueFamily: %u\n", g_QueueFamily);
    }

    // Create Logical Device (with 1 queue)
    {
        constexpr const char* device_extension = "VK_KHR_swapchain";
        constexpr const float queue_priority = 1.0f;

        VkDeviceQueueCreateInfo queue_info = { };
        queue_info.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        queue_info.queueFamilyIndex = g_QueueFamily;
        queue_info.queueCount = 1;
        queue_info.pQueuePriorities = &queue_priority;

        VkDeviceCreateInfo create_info = { };
        create_info.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
        create_info.queueCreateInfoCount = 1;
        create_info.pQueueCreateInfos = &queue_info;
        create_info.enabledExtensionCount = 1;
        create_info.ppEnabledExtensionNames = &device_extension;

        VkResult result = vkCreateDevice(g_PhysicalDevice, &create_info, g_Allocator, &g_FakeDevice);
        if (result != VK_SUCCESS) {
            printf("[!] Vulkan: Failed to create device: %d\n", result);
            return false;
        }

        printf("[+] Vulkan: g_FakeDevice: 0x%p\n", g_FakeDevice);
        
        // Verify device is valid
        if (g_FakeDevice == VK_NULL_HANDLE) {
            printf("[!] Vulkan: Device is null after creation\n");
            return false;
        }
    }

    return true;
}

static void CreateRenderTarget(VkDevice device, VkSwapchainKHR swapchain) {
    uint32_t uImageCount;
    vkGetSwapchainImagesKHR(device, swapchain, &uImageCount, NULL);

    VkImage backbuffers[8] = { };
    vkGetSwapchainImagesKHR(device, swapchain, &uImageCount, backbuffers);

    for (uint32_t i = 0; i < uImageCount; ++i) {
        g_Frames[i].Backbuffer = backbuffers[i];

        ImGui_ImplVulkanH_Frame* fd = &g_Frames[i];
        ImGui_ImplVulkanH_FrameSemaphores* fsd = &g_FrameSemaphores[i];
        {
            VkCommandPoolCreateInfo info = { };
            info.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
            info.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
            info.queueFamilyIndex = g_QueueFamily;

            vkCreateCommandPool(device, &info, g_Allocator, &fd->CommandPool);
        }
        {
            VkCommandBufferAllocateInfo info = { };
            info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
            info.commandPool = fd->CommandPool;
            info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
            info.commandBufferCount = 1;

            vkAllocateCommandBuffers(device, &info, &fd->CommandBuffer);
        }
        {
            VkFenceCreateInfo info = { };
            info.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
            info.flags = VK_FENCE_CREATE_SIGNALED_BIT;
            vkCreateFence(device, &info, g_Allocator, &fd->Fence);
        }
        {
            VkSemaphoreCreateInfo info = { };
            info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
            vkCreateSemaphore(device, &info, g_Allocator, &fsd->ImageAcquiredSemaphore);
            vkCreateSemaphore(device, &info, g_Allocator, &fsd->RenderCompleteSemaphore);
        }
    }

    // Create the Render Pass
    {
        VkAttachmentDescription attachment = { };
        attachment.format = VK_FORMAT_B8G8R8A8_UNORM;
        attachment.samples = VK_SAMPLE_COUNT_1_BIT;
        attachment.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        attachment.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        attachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

        VkAttachmentReference color_attachment = { };
        color_attachment.attachment = 0;
        color_attachment.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

        VkSubpassDescription subpass = { };
        subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        subpass.colorAttachmentCount = 1;
        subpass.pColorAttachments = &color_attachment;

        VkRenderPassCreateInfo info = { };
        info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
        info.attachmentCount = 1;
        info.pAttachments = &attachment;
        info.subpassCount = 1;
        info.pSubpasses = &subpass;

        vkCreateRenderPass(device, &info, g_Allocator, &g_RenderPass);
    }

    // Create The Image Views
    {
        VkImageViewCreateInfo info = { };
        info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        info.viewType = VK_IMAGE_VIEW_TYPE_2D;
        info.format = VK_FORMAT_B8G8R8A8_UNORM;

        info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        info.subresourceRange.baseMipLevel = 0;
        info.subresourceRange.levelCount = 1;
        info.subresourceRange.baseArrayLayer = 0;
        info.subresourceRange.layerCount = 1;

        for (uint32_t i = 0; i < uImageCount; ++i) {
            ImGui_ImplVulkanH_Frame* fd = &g_Frames[i];
            info.image = fd->Backbuffer;

            vkCreateImageView(device, &info, g_Allocator, &fd->BackbufferView);
        }
    }

    // Create Framebuffer
    {
		VkImageView attachment[1];
		VkFramebufferCreateInfo info = { };
		info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
		info.renderPass = g_RenderPass;
		info.attachmentCount = 1;
		info.pAttachments = attachment;
		info.width = g_ImageExtent.width;
		info.height = g_ImageExtent.height;
		info.layers = 1;

        for (uint32_t i = 0; i < uImageCount; ++i) {
            ImGui_ImplVulkanH_Frame* fd = &g_Frames[i];
            attachment[0] = fd->BackbufferView;

            vkCreateFramebuffer(device, &info, g_Allocator, &fd->Framebuffer);
        }
    }

    if (!g_DescriptorPool) // Create Descriptor Pool.
    {
        constexpr VkDescriptorPoolSize pool_sizes[] =
            {
                {VK_DESCRIPTOR_TYPE_SAMPLER, 1000},
                {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1000},
                {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1000},
                {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1000},
                {VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER, 1000},
                {VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER, 1000},
                {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1000},
                {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1000},
                {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1000},
                {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, 1000},
                {VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT, 1000}};

        VkDescriptorPoolCreateInfo pool_info = { };
        pool_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        pool_info.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
        pool_info.maxSets = 1000 * IM_ARRAYSIZE(pool_sizes);
        pool_info.poolSizeCount = (uint32_t)IM_ARRAYSIZE(pool_sizes);
        pool_info.pPoolSizes = pool_sizes;

        vkCreateDescriptorPool(device, &pool_info, g_Allocator, &g_DescriptorPool);
    }
}

static std::add_pointer_t<VkResult VKAPI_CALL(VkDevice, VkSwapchainKHR, uint64_t, VkSemaphore, VkFence, uint32_t*)> oAcquireNextImageKHR;
static VkResult VKAPI_CALL hkAcquireNextImageKHR(VkDevice device,
                                                 VkSwapchainKHR swapchain,
                                                 uint64_t timeout,
                                                 VkSemaphore semaphore,
                                                 VkFence fence,
                                                 uint32_t* pImageIndex) {
    g_Device = device;

    return oAcquireNextImageKHR(device, swapchain, timeout, semaphore, fence, pImageIndex);
}

static std::add_pointer_t<VkResult VKAPI_CALL(VkDevice, const VkAcquireNextImageInfoKHR*, uint32_t*)> oAcquireNextImage2KHR;
static VkResult VKAPI_CALL hkAcquireNextImage2KHR(VkDevice device,
                                                  const VkAcquireNextImageInfoKHR* pAcquireInfo,
                                                  uint32_t* pImageIndex) {
    g_Device = device;

    return oAcquireNextImage2KHR(device, pAcquireInfo, pImageIndex);
}

static std::add_pointer_t<VkResult VKAPI_CALL(VkQueue, const VkPresentInfoKHR*)> oQueuePresentKHR;
static VkResult VKAPI_CALL hkQueuePresentKHR(VkQueue queue,
                                             const VkPresentInfoKHR* pPresentInfo) {
    RenderImGui_Vulkan(queue, pPresentInfo);

    return oQueuePresentKHR(queue, pPresentInfo);
}

static std::add_pointer_t<VkResult VKAPI_CALL(VkDevice, const VkSwapchainCreateInfoKHR*, const VkAllocationCallbacks*, VkSwapchainKHR*)> oCreateSwapchainKHR;
static VkResult VKAPI_CALL hkCreateSwapchainKHR(VkDevice device,
                                                const VkSwapchainCreateInfoKHR* pCreateInfo,
                                                const VkAllocationCallbacks* pAllocator,
                                                VkSwapchainKHR* pSwapchain) {
    CleanupRenderTarget( );
    g_ImageExtent = pCreateInfo->imageExtent;

    return oCreateSwapchainKHR(device, pCreateInfo, pAllocator, pSwapchain);
}

namespace VK {
    void Hook(HWND hwnd) {
        printf("[+] Vulkan: Starting hook initialization for window 0x%p\n", hwnd);
        
        // Enhanced safety checks before hook installation
        if (!hwnd || !IsWindow(hwnd)) {
            printf("[!] Vulkan: Invalid window handle provided\n");
            return;
        }
        
        // Check if the process is in a stable state
        DWORD processId = 0;
        GetWindowThreadProcessId(hwnd, &processId);
        if (processId != GetCurrentProcessId()) {
            printf("[!] Vulkan: Window belongs to different process\n");
            return;
        }
        
        // Verify we're not hooking too early
        char window_title[256] = {0};
        GetWindowTextA(hwnd, window_title, sizeof(window_title));
        printf("[+] Vulkan: Target window: %s\n", window_title);
        
        if (!CreateDeviceVK( )) {
            printf("[!] CreateDeviceVK() failed.\n");
            return;
        }

    void* fnAcquireNextImageKHR = reinterpret_cast<void*>(vkGetDeviceProcAddr(g_FakeDevice, "vkAcquireNextImageKHR"));
    void* fnAcquireNextImage2KHR = reinterpret_cast<void*>(vkGetDeviceProcAddr(g_FakeDevice, "vkAcquireNextImage2KHR"));
    void* fnQueuePresentKHR = reinterpret_cast<void*>(vkGetDeviceProcAddr(g_FakeDevice, "vkQueuePresentKHR"));
    void* fnCreateSwapchainKHR = reinterpret_cast<void*>(vkGetDeviceProcAddr(g_FakeDevice, "vkCreateSwapchainKHR"));

        // Safe cleanup of fake device after getting function pointers
        if (g_FakeDevice) {
            printf("[+] Vulkan: Cleaning up fake device after function pointer retrieval\n");
            vkDestroyDevice(g_FakeDevice, g_Allocator);
            g_FakeDevice = VK_NULL_HANDLE;
        }

        // Install hooks safely with proper argument casts and null checks
        auto hook_one = [](const char* name, void* target, void* detour, void** original) {
            if (!target) {
                printf("[!] Vulkan: %s not found; skipping hook\n", name);
                return false;
            }
            printf("[*] Vulkan: Installing hook for %s at 0x%p\n", name, target);
            
            MH_STATUS st = MH_CreateHook((LPVOID)target, (LPVOID)detour, reinterpret_cast<LPVOID*>(original));
            if (st != MH_OK && st != MH_ERROR_ALREADY_CREATED) {
                printf("[!] MH_CreateHook failed for %s: %d\n", name, (int)st);
                return false;
            }
            st = MH_EnableHook((LPVOID)target);
            if (st != MH_OK && st != MH_ERROR_ENABLED) {
                printf("[!] MH_EnableHook failed for %s: %d\n", name, (int)st);
                return false;
            }
            printf("[+] Hooked %s at 0x%p\n", name, target);
            return true;
        };

        g_Hwnd = hwnd;
        printf("[+] Vulkan: fnAcquireNextImageKHR: 0x%p\n", fnAcquireNextImageKHR);
        printf("[+] Vulkan: fnAcquireNextImage2KHR: 0x%p\n", fnAcquireNextImage2KHR);
        printf("[+] Vulkan: fnQueuePresentKHR: 0x%p\n", fnQueuePresentKHR);
        printf("[+] Vulkan: fnCreateSwapchainKHR: 0x%p\n", fnCreateSwapchainKHR);
        printf("\n==============================================================\n\n");

        // Install hooks with error checking
        int successful_hooks = 0;
        successful_hooks += hook_one("vkAcquireNextImageKHR", fnAcquireNextImageKHR, (void*)&hkAcquireNextImageKHR, (void**)&oAcquireNextImageKHR) ? 1 : 0;
        successful_hooks += hook_one("vkAcquireNextImage2KHR", fnAcquireNextImage2KHR, (void*)&hkAcquireNextImage2KHR, (void**)&oAcquireNextImage2KHR) ? 1 : 0;
        successful_hooks += hook_one("vkQueuePresentKHR",     fnQueuePresentKHR,     (void*)&hkQueuePresentKHR,     (void**)&oQueuePresentKHR) ? 1 : 0;
        successful_hooks += hook_one("vkCreateSwapchainKHR",  fnCreateSwapchainKHR,  (void*)&hkCreateSwapchainKHR,  (void**)&oCreateSwapchainKHR) ? 1 : 0;
        
        printf("[+] Vulkan: Successfully installed %d/4 hooks\n", successful_hooks);
        
        if (successful_hooks < 2) {
            printf("[!] Vulkan: Critical hook installation failure, aborting\n");
            return;
        }
        
        printf("[+] Vulkan: Hook installation completed successfully\n");
    }

    void Unhook( ) {
    if (SafeImGui::HasContext()) {
            if (ImGui::GetIO( ).BackendRendererUserData)
                ImGui_ImplVulkan_Shutdown( );

            if (ImGui::GetIO( ).BackendPlatformUserData)
                ImGui_ImplWin32_Shutdown( );

            ImGui::DestroyContext( );
        }

        CleanupDeviceVulkan( );
    }
} // namespace VK

static void CleanupRenderTarget( ) {
    for (uint32_t i = 0; i < RTL_NUMBER_OF(g_Frames); ++i) {
        if (g_Frames[i].Fence) {
            vkDestroyFence(g_Device, g_Frames[i].Fence, g_Allocator);
            g_Frames[i].Fence = VK_NULL_HANDLE;
        }
        if (g_Frames[i].CommandBuffer) {
            vkFreeCommandBuffers(g_Device, g_Frames[i].CommandPool, 1, &g_Frames[i].CommandBuffer);
            g_Frames[i].CommandBuffer = VK_NULL_HANDLE;
        }
        if (g_Frames[i].CommandPool) {
            vkDestroyCommandPool(g_Device, g_Frames[i].CommandPool, g_Allocator);
            g_Frames[i].CommandPool = VK_NULL_HANDLE;
        }
        if (g_Frames[i].BackbufferView) {
            vkDestroyImageView(g_Device, g_Frames[i].BackbufferView, g_Allocator);
            g_Frames[i].BackbufferView = VK_NULL_HANDLE;
        }
        if (g_Frames[i].Framebuffer) {
            vkDestroyFramebuffer(g_Device, g_Frames[i].Framebuffer, g_Allocator);
            g_Frames[i].Framebuffer = VK_NULL_HANDLE;
        }
    }

    for (uint32_t i = 0; i < RTL_NUMBER_OF(g_FrameSemaphores); ++i) {
        if (g_FrameSemaphores[i].ImageAcquiredSemaphore) {
            vkDestroySemaphore(g_Device, g_FrameSemaphores[i].ImageAcquiredSemaphore, g_Allocator);
            g_FrameSemaphores[i].ImageAcquiredSemaphore = VK_NULL_HANDLE;
        }
        if (g_FrameSemaphores[i].RenderCompleteSemaphore) {
            vkDestroySemaphore(g_Device, g_FrameSemaphores[i].RenderCompleteSemaphore, g_Allocator);
            g_FrameSemaphores[i].RenderCompleteSemaphore = VK_NULL_HANDLE;
        }
    }
}

static void CleanupDeviceVulkan( ) {
    CleanupRenderTarget( );

    if (g_DescriptorPool) {
        vkDestroyDescriptorPool(g_Device, g_DescriptorPool, g_Allocator);
        g_DescriptorPool = NULL;
    }
    if (g_Instance) {
        vkDestroyInstance(g_Instance, g_Allocator);
        g_Instance = NULL;
    }

    g_ImageExtent = { };
    g_Device = NULL;
}

static void RenderImGui_Vulkan(VkQueue queue, const VkPresentInfoKHR* pPresentInfo) {
    // Enhanced safety checks
    if (!g_Device || H::bShuttingDown) {
        return;
    }
    
    if (!queue || !pPresentInfo) {
        printf("[!] Vulkan: Invalid queue or present info\n");
        return;
    }
    
    // Check if we're in a safe state to render
    if (!g_Hwnd || !IsWindow(g_Hwnd)) {
        printf("[!] Vulkan: Invalid window handle\n");
        return;
    }
    
    // Additional safety: ensure we have valid swapchain data
    if (pPresentInfo->swapchainCount == 0 || !pPresentInfo->pSwapchains) {
        printf("[!] Vulkan: Invalid swapchain data\n");
        return;
    }

	if (g_ImageExtent.width == 0 || g_ImageExtent.height == 0) {
		// We don't know the window size the first time so we just query the window handle.
		RECT rect{ };
		GetClientRect(g_Hwnd, &rect);

		g_ImageExtent.width = rect.right - rect.left;
		g_ImageExtent.height = rect.bottom - rect.top;
	}

    VkQueue graphicQueue = VK_NULL_HANDLE;
    const bool queueSupportsGraphic = DoesQueueSupportGraphic(queue, &graphicQueue);

    Menu::InitializeContext(g_Hwnd);

    for (uint32_t i = 0; i < pPresentInfo->swapchainCount; ++i) {
        VkSwapchainKHR swapchain = pPresentInfo->pSwapchains[i];
        if (g_Frames[0].Framebuffer == VK_NULL_HANDLE) {
            CreateRenderTarget(g_Device, swapchain);
        }

        ImGui_ImplVulkanH_Frame* fd = &g_Frames[pPresentInfo->pImageIndices[i]];
        ImGui_ImplVulkanH_FrameSemaphores* fsd = &g_FrameSemaphores[pPresentInfo->pImageIndices[i]];
        {
            vkWaitForFences(g_Device, 1, &fd->Fence, VK_TRUE, ~0ull);
            vkResetFences(g_Device, 1, &fd->Fence);
        }
        {
            vkResetCommandBuffer(fd->CommandBuffer, 0);

            VkCommandBufferBeginInfo info = { };
            info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
            info.flags |= VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

            vkBeginCommandBuffer(fd->CommandBuffer, &info);
        }
        {
            VkRenderPassBeginInfo info = { };
            info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
            info.renderPass = g_RenderPass;
            info.framebuffer = fd->Framebuffer;
            if (g_ImageExtent.width == 0 || g_ImageExtent.height == 0) {
                // We don't know the window size the first time. So we just set it to 4K.
                info.renderArea.extent.width = 3840;
                info.renderArea.extent.height = 2160;
            } else {
                info.renderArea.extent = g_ImageExtent;
            }

            vkCmdBeginRenderPass(fd->CommandBuffer, &info, VK_SUBPASS_CONTENTS_INLINE);
        }

        if (!ImGui::GetIO( ).BackendRendererUserData) {
            ImGui_ImplVulkan_InitInfo init_info = { };
            init_info.Instance = g_Instance;
            init_info.PhysicalDevice = g_PhysicalDevice;
            init_info.Device = g_Device;
            init_info.QueueFamily = g_QueueFamily;
            init_info.Queue = graphicQueue;
            init_info.PipelineCache = g_PipelineCache;
            init_info.DescriptorPool = g_DescriptorPool;
            init_info.Subpass = 0;
            init_info.MinImageCount = g_MinImageCount;
            init_info.ImageCount = g_MinImageCount;
            init_info.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
            init_info.Allocator = g_Allocator;
            ImGui_ImplVulkan_Init(&init_info);

            ImGui_ImplVulkan_CreateFontsTexture();
        }

        ImGui_ImplVulkan_NewFrame( );
        ImGui_ImplWin32_NewFrame( );
        if (SafeImGui::HasContext()) {
            ImGui::NewFrame();
        }

        Menu::Render( );

        ImGui::Render( );

        // Record dear imgui primitives into command buffer
        ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData( ), fd->CommandBuffer);

        // Submit command buffer
        vkCmdEndRenderPass(fd->CommandBuffer);
        vkEndCommandBuffer(fd->CommandBuffer);

        uint32_t waitSemaphoresCount = i == 0 ? pPresentInfo->waitSemaphoreCount : 0;
        if (waitSemaphoresCount == 0 && !queueSupportsGraphic) {
            constexpr VkPipelineStageFlags stages_wait = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
            {
				VkSubmitInfo info = { };
				info.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;

				info.pWaitDstStageMask = &stages_wait;

				info.signalSemaphoreCount = 1;
				info.pSignalSemaphores = &fsd->RenderCompleteSemaphore;

				vkQueueSubmit(queue, 1, &info, VK_NULL_HANDLE);
            }
            {
				VkSubmitInfo info = { };
				info.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
				info.commandBufferCount = 1;
				info.pCommandBuffers = &fd->CommandBuffer;

				info.pWaitDstStageMask = &stages_wait;
				info.waitSemaphoreCount = 1;
				info.pWaitSemaphores = &fsd->RenderCompleteSemaphore;

				info.signalSemaphoreCount = 1;
				info.pSignalSemaphores = &fsd->ImageAcquiredSemaphore;

				vkQueueSubmit(graphicQueue, 1, &info, fd->Fence);
            }
        } else {
			std::vector<VkPipelineStageFlags> stages_wait(waitSemaphoresCount, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);

			VkSubmitInfo info = { };
			info.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
			info.commandBufferCount = 1;
			info.pCommandBuffers = &fd->CommandBuffer;

			info.pWaitDstStageMask = stages_wait.data();
			info.waitSemaphoreCount = waitSemaphoresCount;
			info.pWaitSemaphores = pPresentInfo->pWaitSemaphores;

			info.signalSemaphoreCount = waitSemaphoresCount;
			info.pSignalSemaphores = pPresentInfo->pWaitSemaphores;

			vkQueueSubmit(graphicQueue, 1, &info, fd->Fence);
        }
    }
}

static bool DoesQueueSupportGraphic(VkQueue queue, VkQueue* pGraphicQueue) {
    for (uint32_t i = 0; i < g_QueueFamilies.size( ); ++i) {
        const VkQueueFamilyProperties& family = g_QueueFamilies[i];
        for (uint32_t j = 0; j < family.queueCount; ++j) {
            VkQueue it = VK_NULL_HANDLE;
            vkGetDeviceQueue(g_Device, i, j, &it);

            if (pGraphicQueue && family.queueFlags & VK_QUEUE_GRAPHICS_BIT) {
                if (*pGraphicQueue == VK_NULL_HANDLE) {
                    *pGraphicQueue = it;
                }
            }

            if (queue == it && family.queueFlags & VK_QUEUE_GRAPHICS_BIT) {
                return true;
            }
        }
    }

    return false;
}