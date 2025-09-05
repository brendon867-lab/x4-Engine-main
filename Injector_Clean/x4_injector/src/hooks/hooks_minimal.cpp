#include <cstdio>
#include <mutex>
#include <thread>
#include <filesystem>

#include <imgui.h>
#include <MinHook.h>

#include "hooks.h"
#include "hook_vulkan.h"
#include "../X4/menu/menu_minimal.h"
#include "../utils/utils.h"
#include "../X4/lua_minimal.h"

static HWND g_hWindow = NULL;
static std::mutex g_mReinitHooksGuard;
static WNDPROC oWndProc = NULL;

static UINT_PTR menuHotkey = VK_INSERT; // Default hotkey, no INI file support

static DWORD WINAPI ReinitializeGraphicalHooks(LPVOID lpParam) {
    std::lock_guard<std::mutex> guard{g_mReinitHooksGuard};

    printf("[!] Hooks will reinitialize!\n");

    HWND hNewWindow = U::GetProcessWindow( );
    while (hNewWindow == reinterpret_cast<HWND>(lpParam)) {
        hNewWindow = U::GetProcessWindow( );
    }

    // Wait for the window to change
    if (hNewWindow != NULL && hNewWindow != reinterpret_cast<HWND>(lpParam)) {
        g_hWindow = hNewWindow;
        
        // Re-initialize Vulkan hooks
        VK::Hook(g_hWindow);
        
        printf("[+] Hooks reinitialized for new window!\n");
    }

    return 0;
}

static LRESULT __stdcall WndProc(const HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    if (uMsg == WM_KEYDOWN) {
        if (wParam == menuHotkey) {
            Menu::bShowMenu = !Menu::bShowMenu;
            return 0;
        }
    } else if (uMsg == WM_DESTROY) {
        HANDLE hHandle = CreateThread(NULL, 0, ReinitializeGraphicalHooks, hWnd, 0, NULL);
        if (hHandle != NULL)
            CloseHandle(hHandle);
    }

    // Forward to ImGui if needed
    extern LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
    if (ImGui_ImplWin32_WndProcHandler(hWnd, uMsg, wParam, lParam))
        return TRUE;

    return CallWindowProc(oWndProc, hWnd, uMsg, wParam, lParam);
}

namespace Hooks {
    void Init( ) {
        printf("LuaExecutor Open Menu hotkey is INSERT (no INI file support in minimal version)\n");

        g_hWindow = U::GetProcessWindow( );
        VK::Hook(g_hWindow);
        oWndProc = reinterpret_cast<WNDPROC>(SetWindowLongPtr(g_hWindow, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(WndProc)));
    }

    void Free( ) {
        if (g_hWindow && oWndProc) {
            SetWindowLongPtr(g_hWindow, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(oWndProc));
        }
        VK::Unhook();
    }
}

namespace H = Hooks;