#pragma once

// Stub implementations for ImGui backends to avoid version conflicts
// These are minimal stubs to allow compilation

#include <imgui.h>
#include <vulkan/vulkan.h>
#include <Windows.h>

// Minimal Vulkan structs to match what hook_vulkan.cpp expects
struct ImGui_ImplVulkanH_Frame {
    VkCommandPool       CommandPool = VK_NULL_HANDLE;
    VkCommandBuffer     CommandBuffer = VK_NULL_HANDLE;
    VkFence             Fence = VK_NULL_HANDLE;
    VkImage             Backbuffer = VK_NULL_HANDLE;
    VkImageView         BackbufferView = VK_NULL_HANDLE;
    VkFramebuffer       Framebuffer = VK_NULL_HANDLE;
};

struct ImGui_ImplVulkanH_FrameSemaphores {
    VkSemaphore         ImageAcquiredSemaphore = VK_NULL_HANDLE;
    VkSemaphore         RenderCompleteSemaphore = VK_NULL_HANDLE;
};

struct ImGui_ImplVulkan_InitInfo {
    VkInstance          Instance = VK_NULL_HANDLE;
    VkPhysicalDevice    PhysicalDevice = VK_NULL_HANDLE;
    VkDevice            Device = VK_NULL_HANDLE;
    uint32_t            QueueFamily = (uint32_t)-1;
    VkQueue             Queue = VK_NULL_HANDLE;
    VkPipelineCache     PipelineCache = VK_NULL_HANDLE;
    VkDescriptorPool    DescriptorPool = VK_NULL_HANDLE;
    uint32_t            Subpass = 0;
    uint32_t            MinImageCount = 2;
    uint32_t            ImageCount = 2;
    VkSampleCountFlagBits MSAASamples = VK_SAMPLE_COUNT_1_BIT;
    const VkAllocationCallbacks* Allocator = nullptr;
};

// Stub function declarations
// Stub function declarations
bool ImGui_ImplVulkan_Init(ImGui_ImplVulkan_InitInfo* info);
void ImGui_ImplVulkan_Shutdown();
void ImGui_ImplVulkan_NewFrame();
void ImGui_ImplVulkan_RenderDrawData(ImDrawData* draw_data, VkCommandBuffer command_buffer);
bool ImGui_ImplVulkan_CreateFontsTexture();

bool ImGui_ImplWin32_Init(void* hwnd);
void ImGui_ImplWin32_Shutdown();
void ImGui_ImplWin32_NewFrame();

// External function declarations that may be called from other files
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);