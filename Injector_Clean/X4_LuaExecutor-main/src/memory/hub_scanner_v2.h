#pragma once

#include <windows.h>
#include <string>
#include <vector>
#include <fstream>
#include <atomic>
#include <memory>
#include <cstdint>
#include <map>

// Use vcpkg-managed nlohmann/json
#include <nlohmann/json.hpp>
using json = nlohmann::json;

#pragma once

#include <windows.h>
#include <string>
#include <vector>
#include <fstream>
#include <atomic>
#include <memory>
#include <cstdint>
#include <map>
#include <chrono>

#include <nlohmann/json.hpp>
using json = nlohmann::json;

// Forward declaration for the IPC client
class IPCClient;

// Function pointer type for the original hooked function
using HubUpdateFunction = void(__fastcall*)(void*, void*, void*, void*);

// Function pointer type for GetClassType (adjust signature as needed)
using GetTypeFn = uint32_t(__fastcall*)(void*);

struct GameObjectData {
    uint64_t timestamp = 0;
    uint64_t ptr = 0;
    uint64_t vtbl = 0;
    uint16_t type = 0;
    uint16_t vec_offset = 0;
    uint32_t vec_index = 0;
};

struct HubScannerConfig {
    bool enabled = false;
    bool logging_enabled = true;
    bool console_logging_enabled = false;
    bool ipc_enabled = true;
    uint32_t max_objects_per_frame = 10000;
    std::string log_file_path = "hub_scanner.log";
    std::string ipc_pipe_name = "X4_AI_Pipe";
};

// Struct for vector offsets, needed by implementation
struct VectorPair {
    size_t start_offset;
    size_t end_offset;
    const char* name;
};

class HubScanner {
public:
    // --- Type Definitions ---
    using HubFunction = void (*)(void* rcx, void* rdx, void* r8, void* r9);
    using GetTypeFn = int(__fastcall*)(void*);

    HubScanner();
    ~HubScanner();

    void Initialize(const HubScannerConfig& config);
    void Shutdown();
    void SetEnabled(bool enabled);
    bool IsEnabled() const;
    HubScannerConfig GetConfig() const;
    void SetConfig(const HubScannerConfig& config);
    void TriggerDump(); // For testing

    // Stats
    bool IsInitialized() const;
    bool IsHookInstalled() const;
    uint64_t GetHookAddress() const;
    uint64_t GetFrameCount() const;
    uint64_t GetTotalObjects() const;
    uint32_t GetErrorCount() const;

    // The hook function must be static and needs access to the instance
    static void HubHookCallback(void* rcx, void* rdx, void* mgr, void* r9);

private:
    // Private Methods
    void ScanForFunction();
    bool InstallHookInternal();
    void RemoveHook();
    void ProcessManager(void* pManager);
    void OutputObject(const GameObjectData& data);
    bool IsValidObject(void* p, const char* name);
    uint16_t GetObjectType(void* object);
    void StreamToIPC(const GameObjectData& data);
    void LogToFile(const std::string& text);
    void LogToConsole(const std::string& text);
    
    uint8_t* ScanPattern(const uint8_t* base, size_t size, const char* pattern);
    bool GetTextSection(uint8_t*& start, size_t& size);

    // State
    HubScannerConfig config_;
    std::atomic<bool> initialized_ = false;
    std::atomic<bool> scanner_enabled_ = false;
    std::atomic<bool> hook_installed_ = false;
    std::atomic<uint32_t> hook_error_count_ = 0;
    uintptr_t hook_address_ = 0;
    std::unique_ptr<IPCClient> ipc_client_;
    HANDLE log_file_handle_ = INVALID_HANDLE_VALUE;
    uint64_t frame_count_ = 0;
    uint64_t total_objects_ = 0;
    bool minhook_initialized_by_us_ = false;

    // Hook-specific members
    inline static HubUpdateFunction original_function_ = nullptr;
};

