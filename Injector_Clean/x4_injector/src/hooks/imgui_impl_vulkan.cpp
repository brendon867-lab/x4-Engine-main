#include "imgui_impl_stubs.h"

// Vulkan backend stub implementations  
bool ImGui_ImplVulkan_Init(ImGui_ImplVulkan_InitInfo* info) { 
    return true; 
}

void ImGui_ImplVulkan_Shutdown() {
}

void ImGui_ImplVulkan_NewFrame() {
}

void ImGui_ImplVulkan_RenderDrawData(ImDrawData* draw_data, VkCommandBuffer command_buffer) {
}

bool ImGui_ImplVulkan_CreateFontsTexture() { 
    return true; 
}