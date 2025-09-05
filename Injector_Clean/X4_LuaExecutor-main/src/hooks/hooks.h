#pragma once
#include <Windows.h>

namespace Hooks {
    void Init();
    void Free();
    // Asynchronously reinitialize graphical hooks for a new or recreated window
    void ReinitializeGraphicalHooksAsync(HWND hWnd);
    
    inline bool bShuttingDown;
}

namespace H = Hooks;
