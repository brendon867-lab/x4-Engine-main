// dllmain.cpp : Defines the entry point for the DLL application.
#include <Windows.h>
#include <iostream>
#include <sstream>
#include <thread>
#include <atomic>
#include <memory>
#include <chrono>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <ctime>

// Global shutdown flag to prevent memory scans during exit
std::atomic<bool> g_shutting_down{false};

#include "utils/console.h"

#include "hooks/hooks.h"
#include "utils/utils.h"

#include "MinHook.h"

#include "X4/menu/menu.h"
#include "X4/lua.h"
// Crash-guard hook for X4.exe callee
#include "hooks/hook_x4_togglecore.h"

// IPC Integration
#include "ipc/pipe_client.h"
#include "ipc/ipc_file_logger.h"
#include "memory/game_data_extractor.h"
// #include "memory/hub_scanner_integration.h"  // Temporarily disabled
#include "memory/hub_scanner_integration_v2.h"  // New HUB scanner implementation
#include "engine/EngineCore.h"
#include "force_scan.h"
#include <nlohmann/json.hpp>

// Global IPC state
static std::atomic<bool> g_ipc_initialized{false};
static std::unique_ptr<x4::ipc::PipeClient> g_ipc_client;
static std::atomic<bool> g_ipc_running{true};

// Global HubScanner
static std::unique_ptr<x4::memory::HubScannerIntegration> g_hub_scanner;

DWORD WINAPI OnProcessAttach(LPVOID lpParam);
DWORD WINAPI OnProcessDetach(LPVOID lpParam);
DWORD WINAPI IpcWorkerThread(LPVOID lpParam);

BOOL APIENTRY DllMain(HMODULE hModule, DWORD  ul_reason_for_call, LPVOID lpReserved) {
    if (ul_reason_for_call == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);

        HANDLE hHandle = CreateThread(NULL, 0, OnProcessAttach, hModule, 0, NULL);
        if (hHandle != NULL) {
            CloseHandle(hHandle);
        }
    }
    else if (ul_reason_for_call == DLL_PROCESS_DETACH && !lpReserved) {
        OnProcessDetach(NULL);
    }

    return TRUE;
}

DWORD WINAPI OnProcessAttach(LPVOID lpParam) {
    // Give the process time to stabilize before any injection activities
    Sleep(3000);
    
    // Initialize console first for debugging
    Console::Alloc();
    printf("[INJECTOR] Starting LuaExecutor initialization...\n");
    printf("[INJECTOR] Process ID: %u\n", GetCurrentProcessId());
    
    // Initialize MinHook with error checking
    MH_STATUS mh_status = MH_Initialize();
    if (mh_status != MH_OK) {
        printf("[!] MinHook initialization failed: %d\n", mh_status);
        // Continue anyway but log the error
    } else {
        printf("[+] MinHook initialized successfully\n");
    }
    
    // Install immediate crash-guard at X4.exe + 0x004C45E0 (ctx null check)
    if (InstallToggleCoreNullGuard()) {
        printf("[INJECTOR] Installed ToggleCore null-guard hook\n");
    } else {
        printf("[INJECTOR] ToggleCore null-guard not installed\n");
    }

    // Initialize hooks system with safety delay
    try {
        H::Init();
        printf("[+] Hook system initialized\n");
    } catch (const std::exception& e) {
        printf("[!] Hook system initialization failed: %s\n", e.what());
        return 1;
    } catch (...) {
        printf("[!] Hook system initialization failed with unknown exception\n");
        return 1;
    }

    // Smoke test: verify we can write to the save directory
    try {
        std::string testDir = "C:\\Users\\brend\\Documents\\GitHub\\Injector\\temp";
        char* envSaveDir = nullptr;
        size_t envSize = 0;
        if (_dupenv_s(&envSaveDir, &envSize, "X4_IPC_SAVE_DIR") == 0 && envSaveDir != nullptr) {
            testDir = std::string(envSaveDir);
            free(envSaveDir);
        }
        
        std::filesystem::create_directories(testDir);
        std::string testFile = testDir + "\\injector_startup_test.txt";
        std::ofstream testStream(testFile);
        if (testStream) {
            auto now = std::chrono::system_clock::now();
            auto time_t = std::chrono::system_clock::to_time_t(now);
            char time_buffer[26];
            ctime_s(time_buffer, sizeof(time_buffer), &time_t);
            testStream << "Injector loaded successfully at " << time_buffer;
            testStream << "PID: " << GetCurrentProcessId() << std::endl;
            testStream << "Save directory: " << testDir << std::endl;
            testStream.close();
            printf("[INJECTOR] Smoke test passed - can write to: %s\n", testDir.c_str());
        } else {
            printf("[INJECTOR] WARNING: Cannot write to save directory: %s\n", testDir.c_str());
        }
    } catch (const std::exception& e) {
        printf("[INJECTOR] ERROR in smoke test: %s\n", e.what());
    }

    // Initialize IPC logging (checks X4_IPC_LOGGING environment variable)
    x4::ipc::enable_ipc_logging("x4_injector");
    
    // Initialize Engine Core
    try {
        if (Engine::InitializeEngine()) {
            printf("[ENGINE] EngineCore initialized successfully\n");
            x4::ipc::log_ipc_event("Engine", "EngineCore initialized");
            
            // Set up engine callbacks for demonstration
            Engine::GetEngine().SetPlayerCallback([](const Engine::PlayerData& player) {
                std::ostringstream oss;
                oss << "Engine received player update: credits=" << player.credits 
                    << ", ship=" << player.currentShip;
                x4::ipc::log_ipc_event("EngineCallback", oss.str());
            });
            
            Engine::GetEngine().SetShipCallback([](const Engine::ShipData& ship) {
                std::ostringstream oss;
                oss << "Engine received ship update: " << ship.name 
                    << " (id=" << ship.id << ", hull=" << ship.hull << ")";
                x4::ipc::log_ipc_event("EngineCallback", oss.str());
            });
            
        } else {
            printf("[ENGINE] Failed to initialize EngineCore\n");
            x4::ipc::log_ipc_error("Failed to initialize EngineCore");
        }
    } catch (const std::exception& e) {
        printf("[ENGINE] Exception initializing EngineCore: %s\n", e.what());
        x4::ipc::log_ipc_error(std::string("EngineCore init exception: ") + e.what());
    }
    
    // Initialize memory extraction system
    x4::memory::initialize_memory_extraction();

    // Initialize HubScanner Integration
    try {
        g_hub_scanner = std::make_unique<x4::memory::HubScannerIntegration>();
        if (g_hub_scanner->Initialize()) {
            printf("[HUB_SCANNER] HubScanner initialized successfully\n");
            printf("[HUB_SCANNER] Scanner starts DISABLED - use in-game menu to enable\n");
        } else {
            printf("[HUB_SCANNER] Failed to initialize HubScanner\n");
        }
    } catch (const std::exception& e) {
        printf("[HUB_SCANNER] Exception initializing HubScanner: %s\n", e.what());
    }

    // Wait for game to be in a stable state before hooking
    printf("[INJECTOR] Waiting for game stabilization...\n");
    int stability_wait = 0;
    bool game_ready = false;
    
    while (stability_wait < 10 && !game_ready) {
        try {
            // Check if X4 window exists and is responsive
            HWND x4_window = FindWindowA(NULL, NULL);
            EnumWindows([](HWND hwnd, LPARAM lParam) -> BOOL {
                char title[256] = {0};
                GetWindowTextA(hwnd, title, sizeof(title));
                if (strstr(title, "X4") != nullptr) {
                    HWND* result = reinterpret_cast<HWND*>(lParam);
                    *result = hwnd;
                    return FALSE; // Stop enumeration
                }
                return TRUE; // Continue enumeration
            }, reinterpret_cast<LPARAM>(&x4_window));
            
            if (x4_window && IsWindow(x4_window)) {
                printf("[+] X4 window found, checking responsiveness...\n");
                if (IsWindowVisible(x4_window)) {
                    game_ready = true;
                }
            }
        } catch (...) {
            printf("[!] Exception during stability check\n");
        }
        
        if (!game_ready) {
            Sleep(2000);
            stability_wait++;
        }
    }
    
    if (game_ready) {
        printf("[+] Game appears stable, proceeding with injection\n");
    } else {
        printf("[!] Game stability timeout, proceeding anyway\n");
    }

    if (!Lua::HookGame())
    {
        printf("Failed to hook game process, LuaExecutor.dll will unload\n");
        Utils::UnloadDLL();
        return 0;
    }
    printf("[+] Lua hooks installed successfully\n");

    // Enable the ToggleCore guard after Lua hooks are ready
    printf("[+] Enabling ToggleCore guard after 15-second safety delay...\n");
    std::thread([]() {
        Sleep(15000);  // 15 second delay for game to fully initialize
        SetGameReady(true);
    }).detach();

    // Start IPC worker thread
    HANDLE hIpcThread = CreateThread(NULL, 0, IpcWorkerThread, NULL, 0, NULL);
    if (hIpcThread != NULL) {
        CloseHandle(hIpcThread);
        printf("IPC worker thread started\n");
    }

    return 0;
}

DWORD WINAPI OnProcessDetach(LPVOID lpParam) {
    // Set shutdown flag immediately to prevent any memory scans during exit
    g_shutting_down.store(true);
    printf("[INJECTOR] Process detaching - setting shutdown flag\n");
    
    // Signal IPC worker to stop and shutdown
    g_ipc_running = false;
    g_ipc_initialized = false;
    g_ipc_client.reset();

    // Shutdown HubScanner
    try {
        if (g_hub_scanner) {
            g_hub_scanner->Shutdown();
            g_hub_scanner.reset();
            printf("[HUB_SCANNER] HubScanner shutdown complete\n");
        }
    } catch (const std::exception& e) {
        printf("[HUB_SCANNER] Exception during HubScanner shutdown: %s\n", e.what());
    }

    // Stop overnight scanner if running
    try {
        StopOvernightScan();
        printf("[SCAN] Overnight scanner stopped\n");
    } catch (const std::exception& e) {
        printf("[SCAN] Exception stopping overnight scanner: %s\n", e.what());
    }

    // Shutdown EngineCore
    try {
        Engine::ShutdownEngine();
        printf("[ENGINE] EngineCore shutdown complete\n");
    } catch (const std::exception& e) {
        printf("[ENGINE] Exception during EngineCore shutdown: %s\n", e.what());
    }

    H::Free();
    MH_Uninitialize();

    Console::Free();

    return 0;
}

DWORD WINAPI IpcWorkerThread(LPVOID lpParam) {
    // Give the main injection some time to stabilize
    Sleep(2000);
    
    printf("[IPC] Starting IPC worker thread...\n");
    
    const char* pipeName = "X4_AI_Pipe";
    int attempt = 0;
    const int maxBackoffMs = 30 * 1000; // 30s

    while (g_ipc_running) {
        try {
            if (!g_ipc_client) {
                g_ipc_client = std::make_unique<x4::ipc::PipeClient>(pipeName);
            }

            printf("[IPC] Attempting to connect to AI engine (attempt %d)...\n", attempt + 1);
            if (g_ipc_client->connect(2000)) {
                printf("[IPC] Connected to AI engine\n");
                g_ipc_initialized = true;

                // Send initial handshake
                nlohmann::json handshake = {
                    {"type", "handshake"},
                    {"source", "injector"},
                    {"timestamp", std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::system_clock::now().time_since_epoch()).count()}
                };

                if (g_ipc_client->send_json(handshake)) {
                    printf("[IPC] Handshake sent successfully\n");
                    try {
                        x4::ipc::log_ipc_message("out", handshake.dump());
                        x4::ipc::log_ipc_event("handshake", "handshake_sent");
                    } catch (...) {}
                }

                // If configured, fire a broad scan that logs files from common locations
                auto should_scan = []() -> std::string {
                    // Check for different scan mode markers
                    
                    // env var trigger for old full scan
                    char* envv = nullptr;
                    size_t envSize = 0;
                    if (_dupenv_s(&envv, &envSize, "X4_IPC_FORCE_SCAN_ALL") == 0 && envv != nullptr) {
                        std::string v(envv);
                        free(envv);
                        if (v == "1" || v == "true") return "full";
                    }

                    // env var trigger for overnight scan
                    if (_dupenv_s(&envv, &envSize, "X4_IPC_OVERNIGHT_SCAN") == 0 && envv != nullptr) {
                        std::string v(envv);
                        free(envv);
                        if (v == "1" || v == "true") return "overnight";
                    }

                    // marker files in injector save dir
                    try {
                        if (std::filesystem::exists("C:\\Users\\brend\\Documents\\GitHub\\Injector\\temp\\force_scan_all.txt")) {
                            return "full";
                        }
                        if (std::filesystem::exists("C:\\Users\\brend\\Documents\\GitHub\\Injector\\temp\\overnight_scan.txt")) {
                            return "overnight";
                        }
                        if (std::filesystem::exists("C:\\Users\\brend\\Documents\\GitHub\\Injector\\temp\\filtered_batch_scan.txt")) {
                            return "filtered_batch";
                        }
                        if (std::filesystem::exists("C:\\Users\\brend\\Documents\\GitHub\\Injector\\temp\\filtered_full_scan.txt")) {
                            return "filtered_full";
                        }
                        if (std::filesystem::exists("C:\\Users\\brend\\Documents\\GitHub\\Injector\\temp\\batch_scan.txt")) {
                            return "batch";
                        }
                    } catch (...) {}

                    return "";
                };

                std::string scan_mode = should_scan();
                if (!scan_mode.empty()) {
                    // run in background to avoid blocking
                    if (scan_mode == "overnight") {
                        std::thread([]() { TriggerOvernightScan(); }).detach();
                        x4::ipc::log_ipc_event("scan", "triggered_overnight_scan");
                    } else if (scan_mode == "filtered_batch") {
                        std::thread([]() { TriggerFilteredBatchScan(); }).detach();
                        x4::ipc::log_ipc_event("scan", "triggered_filtered_batch_scan");
                    } else if (scan_mode == "filtered_full") {
                        std::thread([]() { TriggerFilteredFullScan(); }).detach();
                        x4::ipc::log_ipc_event("scan", "triggered_filtered_full_scan");
                    } else if (scan_mode == "batch") {
                        std::thread([]() { TriggerBatchScan(100); }).detach();
                        x4::ipc::log_ipc_event("scan", "triggered_batch_scan");
                    } else if (scan_mode == "full") {
                        std::thread([]() { TriggerForceScan(); }).detach();
                        x4::ipc::log_ipc_event("scan", "triggered_force_scan");
                    }
                }

                // Stay connected until connection lost or shutdown requested
                while (g_ipc_running && g_ipc_client && g_ipc_client->is_connected()) {
                    // Update EngineCore periodically
                    try {
                        Engine::GetEngine().Update();
                    } catch (...) {
                        // Engine not ready or error - continue
                    }
                    
                    // Ideally poll for incoming messages here
                    Sleep(500);
                }

                if (!g_ipc_running) break;

                printf("[IPC] Connection lost, will retry\n");
                try { x4::ipc::log_ipc_event("connection", "connection_lost"); } catch(...) {}
                g_ipc_initialized = false;
                // Reset client so we recreate on next attempt to avoid stale handles
                g_ipc_client.reset();
                attempt = 0; // reset backoff after a successful connect then drop
            } else {
                // Failed to connect: backoff and retry
                try { x4::ipc::log_ipc_event("connect_attempt_failed", std::to_string(attempt + 1)); } catch(...) {}
                int inner = (std::min)(attempt, 6);
                int candidate = (1 << inner) * 250;
                int backoff = (std::min)(maxBackoffMs, candidate);
                printf("[IPC] Connect attempt %d failed, retrying in %d ms\n", attempt + 1, backoff);
                attempt++;
                Sleep(backoff);
            }
        } catch (const std::exception& e) {
            printf("[IPC] Exception in IPC worker: %s\n", e.what());
            try { x4::ipc::log_ipc_error(std::string("Exception in IPC worker: ") + e.what()); } catch(...) {}
            // small sleep to avoid busy-loop on exception
            Sleep(1000);
            g_ipc_client.reset();
        }
    }

    // Final cleanup
    g_ipc_initialized = false;
    if (g_ipc_client) {
        g_ipc_client->disconnect();
        g_ipc_client.reset();
    }

    printf("[IPC] Worker thread exiting\n");
    return 0;
}
