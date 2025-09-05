// Lightweight helper to ensure ImGui context exists before calling ImGui APIs
#pragma once

#include "imgui.h"

namespace SafeImGui {
    // Ensure a context exists. Returns true if context already existed or was created.
    inline bool EnsureContext() {
        if (ImGui::GetCurrentContext()) return true;
        // Create a new context with default font atlas
        ImGui::CreateContext();
        return (ImGui::GetCurrentContext() != nullptr);
    }

    inline bool HasContext() {
        return ImGui::GetCurrentContext() != nullptr;
    }
}
