// Platform-specific headers first
#include <windows.h>
#include <psapi.h>

// Standard library headers
#include <string>
#include <vector>
#include <sstream>
#include <iomanip>
#include <chrono>
#include <iostream>
#include <functional>
#include <memory>

// Third-party headers
#include <MinHook.h>
#include <nlohmann/json.hpp>

// Project-specific headers
#include "hub_scanner_v2.h"
#include "hub_scanner_api.h"

// This is the single global instance of the scanner, used by the static C API and hook.
// It is defined in hub_scanner_api.cpp
extern HubScanner* g_scanner_instance;
// original_function_ is declared as inline static in hub_scanner_v2.h

using json = nlohmann::json;

// --- AOB Pattern for HUB function ---
static const char* HUB_AOB =
    "48 89 5C 24 ?? 55 56 57 41 54 41 55 41 56 41 57 "
    "48 8D 6C 24 ?? 48 81 EC ?? ?? ?? ?? 48 8B 05 ?? ?? ?? ?? 48 33 C4 "
    "48 89 45 ?? 48 8D 05 ?? ?? ?? ?? C7 41 08 01 00 01 00 33 FF "
    "48 89 01 48 89 79 0C 49 8B D9 4D 8B F0";

// --- Vector registry offsets ---
static const VectorPair kVectorPairs[] = {
    {0x250, 0x258, "VEC_250"},
    {0x2E0, 0x2E8, "VEC_2E0"},
    {0x2E4, 0x2EC, "VEC_2E4"},
    {0x2EC, 0x2F4, "VEC_2EC"},
    {0x2F4, 0x2FC, "VEC_2F4"},
    {0x408, 0x410, "VEC_408"},
    {0x638, 0x640, "VEC_638"},
};

static const size_t kNumVectorPairs = sizeof(kVectorPairs) / sizeof(VectorPair);
static const size_t kGetTypeSlot = 1;

// --- Simple IPC client wrapper ---
class IPCClient {
public:
    IPCClient(const std::string& pipe_name) : pipe_name_(pipe_name) {}
    ~IPCClient() { Disconnect(); }

    bool Connect() {
        if (pipe_handle_ != INVALID_HANDLE_VALUE) {
            return true;
        }
        std::wstring wide_name = std::wstring(pipe_name_.begin(), pipe_name_.end());
        std::wstring pipe_path = L"\\\\.\\pipe\\" + wide_name;
        
        pipe_handle_ = CreateFileW(
            pipe_path.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr
        );
        
        return pipe_handle_ != INVALID_HANDLE_VALUE;
    }
    
    void Disconnect() {
        if (pipe_handle_ != INVALID_HANDLE_VALUE) {
            CloseHandle(pipe_handle_);
            pipe_handle_ = INVALID_HANDLE_VALUE;
        }
    }
    
    bool IsConnected() const {
        return pipe_handle_ != INVALID_HANDLE_VALUE;
    }

    bool Send(const std::string& data) {
        if (!IsConnected()) return false;
        
        DWORD bytes_written;
        return WriteFile(
            pipe_handle_, data.c_str(), static_cast<DWORD>(data.size()), &bytes_written, nullptr
        );
    }
    
private:
    std::string pipe_name_;
    HANDLE pipe_handle_ = INVALID_HANDLE_VALUE;
};

// --- HubScanner Implementation ---

HubScanner::HubScanner() {
    // Constructor: initialize atomic flags and other members.
}

HubScanner::~HubScanner() {
    Shutdown();
}

void HubScanner::Initialize(const HubScannerConfig& config) {
    if (initialized_) {
        return;
    }
    
    SetConfig(config);

    MH_STATUS mh = MH_Initialize();
    if (mh == MH_OK) {
        minhook_initialized_by_us_ = true;
    } else if (mh != MH_ERROR_ALREADY_INITIALIZED) {
        LogToConsole("[HUB_SCANNER] CRITICAL: MinHook initialization failed!");
        return;
    }

    ScanForFunction();
    if (hook_address_ != 0) {
        InstallHookInternal();
    }

    initialized_ = true;
    LogToConsole("[HUB_SCANNER] Initialized.");
}

void HubScanner::Shutdown() {
    if (!initialized_) {
        return;
    }
    
    SetEnabled(false);
    RemoveHook();
    
    if (ipc_client_) {
        ipc_client_->Disconnect();
        ipc_client_.reset();
    }
    
    if (log_file_handle_ != INVALID_HANDLE_VALUE) {
        CloseHandle(log_file_handle_);
        log_file_handle_ = INVALID_HANDLE_VALUE;
    }
    
    if (minhook_initialized_by_us_) {
        MH_Uninitialize();
        minhook_initialized_by_us_ = false;
    }

    initialized_ = false;
    LogToConsole("[HUB_SCANNER] Shutdown complete.");
}

void HubScanner::SetEnabled(bool enabled) {
    scanner_enabled_ = enabled;
}

bool HubScanner::IsEnabled() const {
    return scanner_enabled_;
}

HubScannerConfig HubScanner::GetConfig() const {
    return config_;
}

void HubScanner::SetConfig(const HubScannerConfig& config) {
    bool was_enabled = IsEnabled();
    if (was_enabled) SetEnabled(false);

    config_ = config;

    if (config_.ipc_enabled) {
        if (!ipc_client_ || ipc_client_->IsConnected() == false) {
            ipc_client_ = std::make_unique<IPCClient>(config_.ipc_pipe_name);
            if (!ipc_client_->Connect()) {
                LogToConsole("[HUB_SCANNER] IPC client failed to connect. Disabling IPC.");
                config_.ipc_enabled = false;
                ipc_client_.reset();
            }
        }
    } else {
        ipc_client_.reset();
    }

    if (log_file_handle_ != INVALID_HANDLE_VALUE) {
        CloseHandle(log_file_handle_);
        log_file_handle_ = INVALID_HANDLE_VALUE;
    }
    if (config_.logging_enabled) {
        log_file_handle_ = CreateFileA(
            config_.log_file_path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ,
            nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr
        );
        if (log_file_handle_ == INVALID_HANDLE_VALUE) {
            LogToConsole("[HUB_SCANNER] Failed to open log file. Disabling file logging.");
            config_.logging_enabled = false;
        }
    }

    if (was_enabled) SetEnabled(true);
}

void HubScanner::TriggerDump() {
    if (!initialized_) return;
    
    GameObjectData test_obj = {};
    test_obj.timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    test_obj.ptr = 0x12345678ABCDEF00ULL;
    test_obj.vtbl = 0x12345678AAABBB00ULL;
    test_obj.type = 0x5A;
    test_obj.vec_offset = 0x2E0;
    test_obj.vec_index = 0;
    
    OutputObject(test_obj);
    LogToConsole("[HUB_SCANNER] Test dump triggered.");
}

bool HubScanner::IsInitialized() const { return initialized_; }
bool HubScanner::IsHookInstalled() const { return hook_installed_; }
uint64_t HubScanner::GetHookAddress() const { return hook_address_; }
uint64_t HubScanner::GetFrameCount() const { return frame_count_; }
uint64_t HubScanner::GetTotalObjects() const { return total_objects_; }
uint32_t HubScanner::GetErrorCount() const { return hook_error_count_; }

void HubScanner::ScanForFunction() {
    uint8_t* text_start = nullptr;
    size_t text_size = 0;
    
    if (!GetTextSection(text_start, text_size)) {
        LogToConsole("[HUB_SCANNER] Failed to get .text section.");
        return;
    }
    
    hook_address_ = reinterpret_cast<uintptr_t>(ScanPattern(text_start, text_size, HUB_AOB));
    if (hook_address_ == 0) {
        LogToConsole("[HUB_SCANNER] AOB pattern not found. Scanner will be inactive.");
    } else {
        std::stringstream ss;
        ss << "[HUB_SCANNER] Pattern found at: 0x" << std::hex << hook_address_;
        LogToConsole(ss.str());
    }
}

bool HubScanner::InstallHookInternal() {
    if (hook_installed_ || hook_address_ == 0) {
        return hook_installed_;
    }

    MH_STATUS status = MH_CreateHook(reinterpret_cast<LPVOID>(hook_address_), &HubHookCallback, reinterpret_cast<void**>(&original_function_));
    if (status != MH_OK) {
        LogToConsole("[HUB_SCANNER] Failed to create hook.");
        return false;
    }
    
    status = MH_EnableHook(reinterpret_cast<LPVOID>(hook_address_));
    if (status != MH_OK) {
        LogToConsole("[HUB_SCANNER] Failed to enable hook.");
        MH_RemoveHook(reinterpret_cast<LPVOID>(hook_address_));
        return false;
    }
    
    hook_installed_ = true;
    LogToConsole("[HUB_SCANNER] Hook installed successfully.");
    return true;
}

void HubScanner::RemoveHook() {
    if (!hook_installed_) return;
    
    MH_DisableHook(reinterpret_cast<LPVOID>(hook_address_));
    MH_RemoveHook(reinterpret_cast<LPVOID>(hook_address_));
    hook_installed_ = false;
    LogToConsole("[HUB_SCANNER] Hook removed.");
}

void HubScanner::HubHookCallback(void* rcx, void* rdx, void* mgr, void* r9) {
    // Call original first to not interfere with game logic timing
    if (g_scanner_instance && original_function_) {
        original_function_(rcx, rdx, mgr, r9);
    }

    if (g_scanner_instance && g_scanner_instance->IsEnabled()) {
        try {
            if (mgr) {
                g_scanner_instance->ProcessManager(mgr);
                g_scanner_instance->frame_count_++;
            }
        } catch (...) {
            g_scanner_instance->hook_error_count_++;
            if (g_scanner_instance->IsEnabled()) {
                g_scanner_instance->LogToConsole("[HUB_SCANNER] CRITICAL: Exception in ProcessManager. Disabling scanner.");
                g_scanner_instance->SetEnabled(false);
            }
        }
    }
}

void HubScanner::ProcessManager(void* mgr) {
    if (!IsValidObject(mgr, "ProcessManager::mgr")) return;

    char* manager_base = reinterpret_cast<char*>(mgr);
    
    for (size_t i = 0; i < kNumVectorPairs; ++i) {
        const auto& pair = kVectorPairs[i];
        void** p_vec_start = reinterpret_cast<void**>(manager_base + pair.start_offset);
        void** p_vec_end = reinterpret_cast<void**>(manager_base + pair.end_offset);

        if (IsBadReadPtr(p_vec_start, sizeof(void*)) || IsBadReadPtr(p_vec_end, sizeof(void*))) continue;

        void** vec_start = reinterpret_cast<void**>(*p_vec_start);
        void** vec_end = reinterpret_cast<void**>(*p_vec_end);

        if (vec_start >= vec_end || !IsValidObject(vec_start, "vec_start")) continue;
        
        size_t count = vec_end - vec_start;
        if (count > config_.max_objects_per_frame) continue;

        for (uint32_t j = 0; j < count; ++j) {
            void* p_obj = vec_start[j];
            if (IsValidObject(p_obj, "p_obj")) {
                GameObjectData data;
                data.ptr = reinterpret_cast<uint64_t>(p_obj);
                data.timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::system_clock::now().time_since_epoch()).count();
                data.vtbl = *reinterpret_cast<uint64_t*>(p_obj);
                data.type = GetObjectType(p_obj);
                data.vec_offset = static_cast<uint16_t>(pair.start_offset);
                data.vec_index = j;
                OutputObject(data);
                total_objects_++;
            }
        }
    }
}

void HubScanner::OutputObject(const GameObjectData& data) {
    if (config_.ipc_enabled) StreamToIPC(data);
    if (config_.logging_enabled || config_.console_logging_enabled) {
        std::stringstream ss;
        ss << data.timestamp << " vec[0x" << std::hex << data.vec_offset 
           << "][" << std::dec << data.vec_index << "] obj=0x" << std::hex << data.ptr 
           << " vtbl=0x" << data.vtbl << " type=0x" << data.type;
        
        if (config_.logging_enabled) LogToFile(ss.str() + "\n");
        if (config_.console_logging_enabled) LogToConsole(ss.str());
    }
}

bool HubScanner::IsValidObject(void* p, const char* name) {
    if (!p) return false;
    auto addr = reinterpret_cast<uintptr_t>(p);
    if (addr < 0x10000 || addr >= 0x7FFFFFFFFFFF) return false;
    if (IsBadReadPtr(p, sizeof(void*))) return false;
    uint64_t vtbl = *reinterpret_cast<uint64_t*>(p);
    if (vtbl < 0x10000 || vtbl >= 0x7FFFFFFFFFFF) return false;
    if (IsBadReadPtr(reinterpret_cast<void*>(vtbl), sizeof(void*))) return false;
    return true;
}

uint16_t HubScanner::GetObjectType(void* object) {
    if (!object) return 0;
    void** vtable = *reinterpret_cast<void***>(object);
    if (IsBadReadPtr(vtable, sizeof(void*) * (kGetTypeSlot + 1))) return 0;
    auto get_type_fn = reinterpret_cast<GetTypeFn>(vtable[kGetTypeSlot]);
    if (IsBadCodePtr(reinterpret_cast<FARPROC>(get_type_fn))) return 0;
    return static_cast<uint16_t>(get_type_fn(object));
}

void HubScanner::StreamToIPC(const GameObjectData& data) {
    if (!ipc_client_ || !ipc_client_->IsConnected()) return;
    
    json j;
    j["ts"] = data.timestamp;
    j["vec_off"] = data.vec_offset;
    j["vec_idx"] = data.vec_index;
    j["ptr"] = data.ptr;
    j["vtbl"] = data.vtbl;
    j["type"] = data.type;
    
    ipc_client_->Send(j.dump() + "\n");
}

void HubScanner::LogToFile(const std::string& text) {
    if (log_file_handle_ != INVALID_HANDLE_VALUE) {
        DWORD bytes_written;
        WriteFile(log_file_handle_, text.c_str(), static_cast<DWORD>(text.size()), &bytes_written, nullptr);
    }
}

void HubScanner::LogToConsole(const std::string& text) {
    if (config_.console_logging_enabled) {
        std::cout << text << std::endl;
    }
}

uint8_t* HubScanner::ScanPattern(const uint8_t* base, size_t size, const char* pattern) {
    auto hex = [](char c) -> int {
        c |= 32;
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return 10 + c - 'a';
        return -1;
    };
    
    std::vector<int> p;
    for (const char* s = pattern; *s; ) {
        if (*s == ' ') { ++s; continue; }
        if (s[0] == '?' && s[1] == '?') { p.push_back(-1); s += 2; continue; }
        int hi = hex(s[0]), lo = hex(s[1]);
        if (hi == -1 || lo == -1) return nullptr;
        p.push_back((hi << 4) | lo);
        s += 2;
    }
    
    for (size_t i = 0; i + p.size() <= size; ++i) {
        bool ok = true;
        for (size_t j = 0; j < p.size(); ++j) {
            if (p[j] != -1 && base[i + j] != uint8_t(p[j])) {
                ok = false;
                break;
            }
        }
        if (ok) return const_cast<uint8_t*>(base + i);
    }
    return nullptr;
}

bool HubScanner::GetTextSection(uint8_t*& start, size_t& size) {
    auto h = GetModuleHandle(nullptr);
    if (!h) return false;
    auto base = reinterpret_cast<uint8_t*>(h);
    auto dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
    auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return false;
    auto sec = IMAGE_FIRST_SECTION(nt);
    
    for (UINT i = 0; i < nt->FileHeader.NumberOfSections; i++, sec++) {
        if (memcmp(sec->Name, ".text", 5) == 0) {
            start = base + sec->VirtualAddress;
            size = sec->Misc.VirtualSize ? sec->Misc.VirtualSize : sec->SizeOfRawData;
            return true;
        }
    }
    return false;
}