#include "imgui_impl_stubs.h"
#include <windows.h>

// Win32 backend stub implementations
bool ImGui_ImplWin32_Init(void* hwnd) { 
    return true; 
}

void ImGui_ImplWin32_Shutdown() {
}

void ImGui_ImplWin32_NewFrame() {
}

// Stub implementation for the WndProcHandler that might be referenced
IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    return 0; // Return 0 to indicate we didn't handle the message
}