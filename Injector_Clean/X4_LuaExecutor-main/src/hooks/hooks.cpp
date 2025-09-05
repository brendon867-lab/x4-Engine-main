#include <cstdio>
#include <mutex>
#include <thread>
#include <filesystem>
#include <atomic>
#include <vector>
#include <chrono>
#include <fstream>

#include <imgui.h>
#include "../utils/safe_imgui.h"
#include <MinHook.h>
#include <INIReader.h>

#include "hooks.h"
#include "hook_vulkan.h"
#include "../X4/menu/menu.h"
#include "../utils/utils.h"
#include "../X4/lua.h"



static HWND g_hWindow = NULL;
static std::mutex g_mReinitHooksGuard;
static std::thread g_reinitMonitorThread;
static std::atomic<bool> g_reinitMonitorRun{false};

static UINT_PTR menuHotkey;
static UINT_PTR reinitHotkey;

static DWORD WINAPI ReinitializeGraphicalHooks(LPVOID lpParam) {
    std::lock_guard<std::mutex> guard{g_mReinitHooksGuard};

    printf("[!] Hooks will reinitialize!\n");

    HWND hNewWindow = U::GetProcessWindow( );
    while (hNewWindow == reinterpret_cast<HWND>(lpParam)) {
        hNewWindow = U::GetProcessWindow( );
    }

    H::bShuttingDown = true;

    H::Free( );
    H::Init( );

    H::bShuttingDown = false;
    Menu::bShowMenu = true;

    return 0;
}

void Hooks::ReinitializeGraphicalHooksAsync(HWND hWnd) {
    HANDLE hHandle = CreateThread(NULL, 0, ReinitializeGraphicalHooks, hWnd, 0, NULL);
    if (hHandle != NULL) {
        CloseHandle(hHandle);
    }
}

static void ReinitMonitorThreadFunc() {
    std::vector<std::filesystem::path> candidates;
    // Candidate locations: plugin folder next to game's working dir, and repository temp path
    candidates.emplace_back(std::filesystem::current_path() / "plugins" / "LuaExecutor" / "reinit_hooks.txt");
    candidates.emplace_back("C:/Users/brend/Documents/GitHub/Injector/temp/reinit_hooks.txt");

    while (g_reinitMonitorRun.load()) {
        for (const auto& p : candidates) {
            try {
                if (std::filesystem::exists(p)) {
                    printf("[*] Reinit marker found: %s\n", p.string().c_str());
                    Hooks::ReinitializeGraphicalHooksAsync(g_hWindow);
                    Menu::bShowMenu = true;
                    std::error_code ec;
                    std::filesystem::remove(p, ec);
                    if (ec) printf("[!] Failed to remove reinit marker: %s (%s)\n", p.string().c_str(), ec.message().c_str());
                    // avoid rapid re-triggers
                    std::this_thread::sleep_for(std::chrono::seconds(2));
                }
            } catch (...) { }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
}

static WNDPROC oWndProc;
static LRESULT WINAPI WndProc(const HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    if (uMsg == WM_KEYDOWN)
    {
    if (wParam == menuHotkey)
    {
            // If ImGui context isn't available, trigger a reinitialization of graphical hooks
            if (!SafeImGui::HasContext()) {
                printf("[*] Hotkey pressed but ImGui context missing; reinitializing hooks...\n");
                Hooks::ReinitializeGraphicalHooksAsync(hWnd ? hWnd : g_hWindow);
                // Show menu flag so the UI will attempt to initialize once hooks are back
                Menu::bShowMenu = true;
            } else {
                Menu::bShowMenu = !Menu::bShowMenu;
            }
            return 0;
        }
        if (wParam == reinitHotkey) {
            printf("[*] Reinit hotkey pressed; reinitializing hooks...\n");
            Hooks::ReinitializeGraphicalHooksAsync(hWnd ? hWnd : g_hWindow);
            Menu::bShowMenu = true;
            return 0;
        }
    } else if (uMsg == WM_DESTROY)
    {
        HANDLE hHandle = CreateThread(NULL, 0, ReinitializeGraphicalHooks, hWnd, 0, NULL);
        if (hHandle != NULL)
            CloseHandle(hHandle);
    }

    LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
    if (Menu::bShowMenu) {
        
         return ImGui_ImplWin32_WndProcHandler(hWnd, uMsg, wParam, lParam) == 0;
    }

    return CallWindowProc(oWndProc, hWnd, uMsg, wParam, lParam);
}

namespace Hooks {
    void Init( ) {

		std::filesystem::path iniPath = std::filesystem::current_path() / "plugins" / "LuaExecutor" / "LuaExecutor.ini";
        INIReader config(iniPath.string());

        if (config.ParseError() == -1)
            printf("Error! Failed to parse LuaExecutor.ini!");

    menuHotkey = config.GetInteger("Hotkeys", "OpenMenu", VK_INSERT);
    reinitHotkey = config.GetInteger("Hotkeys", "ReinitHooks", VK_F9);
    printf("LuaExecutor Open Menu default hotkey is \"0x2D (INSERT)\", current assignment is 0x%02x\n", (unsigned int)menuHotkey);
    printf("LuaExecutor Reinit Hooks default hotkey is F9, current assignment is 0x%02x\n", (unsigned int)reinitHotkey);

        g_hWindow = U::GetProcessWindow( );
        VK::Hook(g_hWindow);
        oWndProc = reinterpret_cast<WNDPROC>(SetWindowLongPtr(g_hWindow, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(WndProc)));

        // Start background monitor for reinit marker files
        g_reinitMonitorRun.store(true);
        g_reinitMonitorThread = std::thread(ReinitMonitorThreadFunc);
    }

    void Free( ) {
        if (oWndProc) {
            SetWindowLongPtr(g_hWindow, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(oWndProc));
        }

        MH_DisableHook(MH_ALL_HOOKS);
        std::this_thread::sleep_for(std::chrono::milliseconds(100));

        // Stop monitor thread
        g_reinitMonitorRun.store(false);
        if (g_reinitMonitorThread.joinable()) g_reinitMonitorThread.join();

        VK::Unhook( );
    }
} // namespace Hooks
