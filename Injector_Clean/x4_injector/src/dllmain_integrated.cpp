// dllmain_integrated.cpp - Full LuaExecutor with phase1 IPC integration
#include <Windows.h>
#include <iostream>
#include <thread>
#include <chrono>
#include <atomic>
#include <vector>
#include <sstream>
#include <fstream>
#include <iomanip>

// LuaExecutor components
#include "utils/console.h"
#include "hooks/hooks.h"
#include "utils/utils.h"
#include "MinHook.h"
#include "X4/menu/menu.h"
#include "X4/lua.h"

// Phase1 IPC components - updated to use simple working implementation
#include "telemetry_collector.h"
#include "logging.h"
#include "pipe_client_simple.h"  // Use simple working implementation
#include "ipc_common_simple.h"   // Use simple working implementation
#include <nlohmann/json.hpp>
#include <fstream>
#include <string>
#include <ctime>

// logging.h provides injector_log_to_temp and Injector_PushTelemetry

// Ensure forward declarations are visible in case logging.h is conditionally compiled
extern void injector_log_to_temp(const std::string& s);
extern void Injector_PushTelemetry(const char* json);

static x4::injector::TelemetryCollector* gTelemetryCollector = nullptr;
static x4::ipc::PipeClient* gIpcClient = nullptr;
static std::atomic<bool> g_ipc_allowed{false};
static PVOID g_veh_handle = nullptr;

// Forward declarations so functions can reference them before namespace definition
namespace integrated {
    void ipc_worker();
    void startup_log(HMODULE hModule);
}

static unsigned int read_hook_wait_ms() {
    unsigned int delayMs = 30000; // default 30s
    char buf[64] = {0};
    DWORD read = GetEnvironmentVariableA("X4_HOOK_WAIT_MS", buf, sizeof(buf));
    if (read > 0) {
        try {
            unsigned long v = std::stoul(buf);
            if (v <= 120000) delayMs = static_cast<unsigned int>(v);
        } catch(...) {}
    }
    return delayMs;
}

static DWORD WINAPI GuardedHookInitThread(LPVOID lpParam)
{
    HMODULE hModule = (HMODULE)lpParam;
    unsigned int waitMs = read_hook_wait_ms();
    unsigned int waited = 0;
    const unsigned int poll = 200;
    injector_log_to_temp(std::string("GuardedHookInit: waiting up to ") + std::to_string(waitMs) + " ms for lua51_64.dll");

    while (waited < waitMs) {
        if (GetModuleHandleA("lua51_64.dll") != NULL) {
            injector_log_to_temp("GuardedHookInit: lua51_64.dll detected");
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(poll));
        waited += poll;
    }

    if (waited >= waitMs) {
        injector_log_to_temp("GuardedHookInit: timeout reached without lua51_64.dll");
    }

    // Wait for OpenAL (if present) to avoid racing the audio subsystem.
    auto read_openal_stabilize_ms = []() -> unsigned int {
        unsigned int def = 3000; // default 3s stabilization
        char buf[64] = {0};
        DWORD r = GetEnvironmentVariableA("X4_OPENAL_STABILIZE_MS", buf, sizeof(buf));
        if (r > 0) {
            try { unsigned long v = std::stoul(buf); if (v <= 10000) def = static_cast<unsigned int>(v); } catch(...) {}
        }
        return def;
    };

    injector_log_to_temp("GuardedHookInit: checking for openal32.dll presence");
    unsigned int openal_wait_ms = 5000; // max wait for OpenAL to appear
    unsigned int openal_waited = 0;
    bool openal_present = false;
    while (openal_waited < openal_wait_ms) {
        if (GetModuleHandleA("openal32.dll") != NULL) { openal_present = true; break; }
        std::this_thread::sleep_for(std::chrono::milliseconds(poll));
        openal_waited += poll;
    }

    if (openal_present) {
        injector_log_to_temp("GuardedHookInit: openal32.dll detected");
        unsigned int stab = read_openal_stabilize_ms();
        injector_log_to_temp(std::string("GuardedHookInit: waiting stabilization ") + std::to_string(stab) + " ms for audio subsystem");
        std::this_thread::sleep_for(std::chrono::milliseconds(stab));
    } else {
        injector_log_to_temp("GuardedHookInit: openal32.dll not detected within window; proceeding without extra stabilization");
        // Small pause to avoid immediate race in case OpenAL loads immediately after
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }

    // Perform guarded initialization with try/catch
    try {
        MH_Initialize();
        injector_log_to_temp("GuardedHookInit: MinHook initialized");
    } catch (const std::exception &e) {
        injector_log_to_temp(std::string("GuardedHookInit: MH_Initialize exception: ") + e.what());
    } catch (...) {
        injector_log_to_temp("GuardedHookInit: MH_Initialize unknown exception");
    }

    try {
        H::Init();
        injector_log_to_temp("GuardedHookInit: Hooks initialized");
    } catch (const std::exception &e) {
        injector_log_to_temp(std::string("GuardedHookInit: H::Init exception: ") + e.what());
    } catch (...) {
        injector_log_to_temp("GuardedHookInit: H::Init unknown exception");
    }

    try {
        if (!Lua::HookGame()) {
            injector_log_to_temp("GuardedHookInit: Lua::HookGame failed, unloading DLL");
            Utils::UnloadDLL();
            return 0;
        }
        injector_log_to_temp("GuardedHookInit: Lua::HookGame succeeded");
    } catch (const std::exception &e) {
        injector_log_to_temp(std::string("GuardedHookInit: Lua::HookGame exception: ") + e.what());
    } catch (...) {
        injector_log_to_temp("GuardedHookInit: Lua::HookGame unknown exception");
    }

    return 0;
}

// Very small VEH to log exception info and a raw backtrace addresses before crash
static LONG CALLBACK InjectorVehHandler(EXCEPTION_POINTERS* ep)
{
    try {
        std::ostringstream ss;
        ss << "[VEH] Exception code=0x" << std::hex << ep->ExceptionRecord->ExceptionCode
           << " at " << ep->ExceptionRecord->ExceptionAddress;

        // Capture a short stack backtrace (addresses only)
        void* frames[62];
        USHORT count = CaptureStackBackTrace(0, (ULONG)std::size(frames), frames, nullptr);
        ss << " frames=" << std::dec << count << " ";
        for (USHORT i = 0; i < count; ++i) {
            ss << std::hex << frames[i] << " ";
        }

        injector_log_to_temp(ss.str());
    } catch(...) {}

    // Allow normal exception processing after logging
    return EXCEPTION_CONTINUE_SEARCH;
}

// Helper: read delay from env or use default (ms)
static unsigned int read_ipc_delay_ms() {
    unsigned int delayMs = 1000; // default 1s
    char buf[64] = {0};
    DWORD read = GetEnvironmentVariableA("X4_INJECTOR_DELAY_MS", buf, sizeof(buf));
    if (read > 0) {
        try {
            unsigned long v = std::stoul(buf);
            if (v <= 60000) delayMs = static_cast<unsigned int>(v);
        } catch(...) {}
    }
    return delayMs;
}

// Starter thread: waits delay then sets g_ipc_allowed
static DWORD WINAPI ipc_allow_thread(LPVOID) {
    unsigned int delayMs = read_ipc_delay_ms();
    injector_log("INFO", std::string("IPC allow thread sleeping for ") + std::to_string(delayMs) + " ms");
    std::this_thread::sleep_for(std::chrono::milliseconds(delayMs));
    // Extra short wait if OpenAL already loaded
    if (GetModuleHandleA("openal32.dll") != NULL) {
        const unsigned int extra = 2000;
        injector_log("INFO", std::string("openal32 detected; extra wait ") + std::to_string(extra) + " ms");
        std::this_thread::sleep_for(std::chrono::milliseconds(extra));
    }
    g_ipc_allowed.store(true);
    injector_log("INFO", "IPC allowed flag set - IPC workers may start");
    return 0;
}

// Schedule a worker to start once g_ipc_allowed is set
static void schedule_ipc_worker_start() {
    // Launch a thread that waits and then queues the ipc_worker
    auto starter = [](LPVOID) -> DWORD {
        while (!g_ipc_allowed.load()) std::this_thread::sleep_for(std::chrono::milliseconds(100));
        auto wrapper = [](LPVOID) -> DWORD { integrated::ipc_worker(); return 0; };
        QueueUserWorkItem((LPTHREAD_START_ROUTINE)wrapper, nullptr, 0);
        return 0;
    };
    HANDLE h = CreateThread(NULL, 0, starter, nullptr, 0, NULL);
    if (h) CloseHandle(h);
}

namespace integrated {

    // IPC worker thread - updated to use new ipc_lib
    static void ipc_worker() {
        injector_log("INFO", "LuaExecutor: starting IPC worker with new ipc_lib");
        
        // Initialize telemetry collector (guard against exceptions)
        try {
            if (!gTelemetryCollector) {
                gTelemetryCollector = new x4::injector::TelemetryCollector();
                gTelemetryCollector->initialize();
                injector_log("INFO", "LuaExecutor: telemetry collector started");
            }
        } catch (const std::exception& e) {
            injector_log("ERROR", std::string("TelemetryCollector init failed: ") + e.what());
        } catch (...) {
            injector_log("ERROR", "TelemetryCollector init threw unknown exception");
        }

        while (true) {
            try {
                gIpcClient = new x4::ipc::PipeClient("X4_AI_Pipe");
                injector_log("INFO", "LuaExecutor: attempting to connect to AI engine");
                if (!gIpcClient->connect(5000)) {  // 5 second timeout
                    injector_log("INFO", "LuaExecutor: connection failed, retrying in 2s");
                    delete gIpcClient;
                    gIpcClient = nullptr;
                    std::this_thread::sleep_for(std::chrono::milliseconds(2000));
                    continue;
                }
            } catch (const std::exception& e) {
                injector_log("ERROR", std::string("PipeClient connect failed: ") + e.what());
                if (gIpcClient) { delete gIpcClient; gIpcClient = nullptr; }
                std::this_thread::sleep_for(std::chrono::milliseconds(2000));
                continue;
            } catch (...) {
                injector_log("ERROR", "PipeClient connect threw unknown exception");
                if (gIpcClient) { delete gIpcClient; gIpcClient = nullptr; }
                std::this_thread::sleep_for(std::chrono::milliseconds(2000));
                continue;
            }

            injector_log("INFO", "LuaExecutor: connected to AI engine successfully");
            
            // Send test telemetry events
            x4::ipc::Event testEvent;
            testEvent.timestamp = std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch()).count());
            testEvent.source = "injector";
            testEvent.entity_id = "ship_001";
            testEvent.entity_type = "ship";
            testEvent.event = "ship_order_issued";
            testEvent.payload = nlohmann::json{
                {"order_type", "move_to"},
                {"target_position", {100, 200, 300}},
                {"priority", "high"}
            };

            x4::ipc::Message msg = x4::ipc::Message::from_event(testEvent);
            try {
                if (gIpcClient->send_event(testEvent)) {
                    injector_log("INFO", "LuaExecutor: sent test telemetry event");

                    // Read response
                    nlohmann::json response;
                    if (gIpcClient->receive_ack(response, 5000)) {
                        injector_log("INFO", "LuaExecutor: received ACK from AI engine");
                    } else {
                        injector_log("INFO", "LuaExecutor: timeout waiting for ACK");
                    }
                } else {
                    injector_log("INFO", "LuaExecutor: failed to send telemetry");
                }
            } catch (const std::exception& e) {
                injector_log("ERROR", std::string("send_event failed: ") + e.what());
            } catch (...) {
                injector_log("ERROR", "send_event threw unknown exception");
            }

            // Keep connection alive and send periodic telemetry
            while (true) {
                std::this_thread::sleep_for(std::chrono::milliseconds(5000));
                
                // Send periodic telemetry data if available
                if (gTelemetryCollector && gIpcClient) {
                    x4::ipc::Event periodicEvent;
                    periodicEvent.timestamp = std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::system_clock::now().time_since_epoch()).count());
                    periodicEvent.source = "injector";
                    periodicEvent.entity_id = "game_state";
                    periodicEvent.entity_type = "system";
                    periodicEvent.event = "periodic_update";
                    periodicEvent.payload = nlohmann::json{
                        {"frame_count", rand() % 10000},
                        {"player_credits", rand() % 1000000}
                    };

                    x4::ipc::Message periodicMsg = x4::ipc::Message::from_event(periodicEvent);
                    if (!gIpcClient->send_event(periodicEvent)) {
                        injector_log("INFO", "LuaExecutor: connection lost, reconnecting");
                        break;
                    }
                }
            }

            delete gIpcClient;
            gIpcClient = nullptr;
            std::this_thread::sleep_for(std::chrono::milliseconds(1000));
        }
    }

    // Startup log for injection detection
    static void startup_log(HMODULE hModule) {
        wchar_t modPath[MAX_PATH] = {0};
        if (GetModuleFileNameW(hModule, modPath, ARRAYSIZE(modPath)) > 0) {
            std::wstring p(modPath);
            auto pos = p.find_last_of(L"\\/");
            std::wstring dir = (pos != std::wstring::npos) ? p.substr(0, pos + 1) : L"";
            std::wstring logFile = dir + L"x4_injector_startup.log";
            // Convert to UTF-8 narrow for ofstream
            int required = WideCharToMultiByte(CP_UTF8, 0, logFile.c_str(), -1, nullptr, 0, nullptr, nullptr);
            if (required > 0) {
                std::string utf8path(required, '\0');
                WideCharToMultiByte(CP_UTF8, 0, logFile.c_str(), -1, &utf8path[0], required, nullptr, nullptr);
                // remove trailing null
                if (!utf8path.empty() && utf8path.back() == '\0') utf8path.pop_back();
                try {
                    std::ofstream ofs(utf8path, std::ios::app);
                    if (ofs) {
                        auto now = std::time(nullptr);
                        ofs << "LuaExecutor (integrated) loaded at: " << std::asctime(std::localtime(&now));
                        ofs.close();
                    }
                } catch(...) {}
            }
        }
    }
}

// Export functions for external access
extern "C" __declspec(dllexport) void RunProbe() {
    auto wrapper = [](LPVOID) -> DWORD { integrated::ipc_worker(); return 0; };
    QueueUserWorkItem((LPTHREAD_START_ROUTINE)wrapper, nullptr, 0);
}

extern "C" __declspec(dllexport) void PushTelemetry(const char* json) {
    if (!json) return;
    // Delegate to the telemetry collector export which queues data and handles
    // JSON parsing/sending on background threads. This avoids doing heavy
    // processing or direct IPC calls on the caller's thread (which caused
    // modal asserts/messages in crash dumps) and makes the operation non-blocking.
    try {
        Injector_PushTelemetry(json);
    } catch (...) {
        // Swallow all exceptions - never let telemetry cause a modal dialog
    }
}

DWORD WINAPI OnProcessAttach(LPVOID lpParam);
DWORD WINAPI OnProcessDetach(LPVOID lpParam);

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved) {
    if (ul_reason_for_call == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);

        injector_log_to_temp("DLL_PROCESS_ATTACH entered");

        // Register VEH early so we capture any exceptions during init
        g_veh_handle = AddVectoredExceptionHandler(1, (PVECTORED_EXCEPTION_HANDLER)InjectorVehHandler);
        injector_log_to_temp("VEH registered");

        // Schedule startup log (use no-capture lambda so function pointer is valid)
        QueueUserWorkItem([](LPVOID param) -> DWORD {
            integrated::startup_log((HMODULE)param);
            injector_log_to_temp("startup_log executed");
            return 0;
        }, hModule, WT_EXECUTEDEFAULT);

        // Schedule main initialization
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
    HMODULE hModule = (HMODULE)lpParam;
    // Initialize LuaExecutor components (defer heavy hooking to guarded thread)
    injector_log_to_temp("OnProcessAttach: starting");
    Console::Alloc();
    injector_log_to_temp("Console allocated");

    // Start guarded hook init thread to avoid early-init races
    HANDLE hGuard = CreateThread(NULL, 0, GuardedHookInitThread, hModule, 0, NULL);
    if (hGuard) CloseHandle(hGuard);

    printf("[LuaExecutor] Guarded hook init scheduled, IPC worker starting...\n");

    // Start ipc allow thread and schedule ipc worker once allowed
    HANDLE hAllow = CreateThread(NULL, 0, ipc_allow_thread, nullptr, 0, NULL);
    if (hAllow) CloseHandle(hAllow);
    injector_log_to_temp("IPC allow thread started");
    schedule_ipc_worker_start();
    injector_log_to_temp("IPC worker scheduled");

    return 0;
}

DWORD WINAPI OnProcessDetach(LPVOID lpParam) {
    // Cleanup IPC client
    if (gIpcClient) {
        delete gIpcClient;
        gIpcClient = nullptr;
    }

    // Cleanup telemetry
    if (gTelemetryCollector) {
        delete gTelemetryCollector;
        gTelemetryCollector = nullptr;
    }

    // Cleanup LuaExecutor components
    H::Free();
    MH_Uninitialize();
    Console::Free();

    injector_log_to_temp("OnProcessDetach: cleanup done");

    if (g_veh_handle) {
        RemoveVectoredExceptionHandler(g_veh_handle);
        g_veh_handle = nullptr;
        injector_log_to_temp("VEH unregistered");
    }

    return 0;
}