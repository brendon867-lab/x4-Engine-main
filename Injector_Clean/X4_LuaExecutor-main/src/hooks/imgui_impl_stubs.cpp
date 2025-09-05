#include "imgui_impl_stubs.h"
#include "imgui.h"

// Stub implementations for all ImGui backend functions
bool ImGui_ImplVulkan_Init(ImGui_ImplVulkan_InitInfo* info) { return true; }
void ImGui_ImplVulkan_Shutdown() {}
void ImGui_ImplVulkan_NewFrame() {
    // Ensure DisplaySize is valid before any code uses it
    ImGuiIO& io = ImGui::GetIO();
    if (io.DisplaySize.x <= 0.0f || io.DisplaySize.y <= 0.0f) {
        io.DisplaySize = ImVec2(800.0f, 600.0f);
    }
}
void ImGui_ImplVulkan_RenderDrawData(ImDrawData* draw_data, VkCommandBuffer command_buffer) {}
bool ImGui_ImplVulkan_CreateFontsTexture() { return true; }

bool ImGui_ImplWin32_Init(void* hwnd) {
    // Ensure DisplaySize is valid immediately after init to avoid asserts
    ImGuiIO& io = ImGui::GetIO();
    if (io.DisplaySize.x <= 0.0f || io.DisplaySize.y <= 0.0f) {
        io.DisplaySize = ImVec2(800.0f, 600.0f);
    }
    return true;
}
void ImGui_ImplWin32_Shutdown() {}
void ImGui_ImplWin32_NewFrame() {
    ImGuiIO& io = ImGui::GetIO();
    if (io.DisplaySize.x <= 0.0f || io.DisplaySize.y <= 0.0f) {
        io.DisplaySize = ImVec2(800.0f, 600.0f);
    }
}

// Stub implementation for the WndProcHandler that might be referenced
IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    return 0; // Return 0 to indicate we didn't handle the message
}