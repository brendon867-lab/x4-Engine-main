#include <Windows.h>
#include <cstdint>
#include <cstdio>
#include <atomic>
#include <mutex>
#include <fstream>
#include <filesystem>
#include <string>
#include <chrono>
#include <sstream>
#include <iomanip>
#include "MinHook.h"
#include "hook_x4_togglecore.h"

// X4 8.00 – callee at 0x1404C45E0 (RVA 0x004C45E0)
// Observed calling convention: RCX=this, RDX=ctx, R8=out/int*, R9=maybe extra
// Use full-width return to avoid truncation until semantics are confirmed.
using ToggleCore_t = uintptr_t(__fastcall*)(void* self, void* ctx, void* out_param, void* a4);
static ToggleCore_t Real_ToggleCore = nullptr;
#include <windows.h>
#include <mutex>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <atomic>
#include <chrono>
#include "MinHook.h"

static std::atomic<uint64_t> g_togglecore_null_count{0};
static std::atomic<bool> g_game_ready{false};
static std::atomic<uint64_t> g_early_boot_blocks{0};
static std::once_flag g_log_once;
static std::mutex g_log_mtx;
static std::filesystem::path g_log_path;

static std::filesystem::path GetGuardLogDir() {
    // Prefer X4_IPC_SAVE_DIR if set, else repo temp path, else C:\temp
    wchar_t buf[1024] = {0};
    DWORD n = GetEnvironmentVariableW(L"X4_IPC_SAVE_DIR", buf, 1024);
    if (n > 0 && n < 1024) {
        return std::filesystem::path(buf);
    }
    // Fallback to repository temp (developer path)
    return std::filesystem::path(L"C:/Users/brend/Documents/GitHub/Injector/temp");
}

static void InitGuardLogPathOnce() {
    std::call_once(g_log_once, [](){
        try {
            auto dir = GetGuardLogDir();
            std::error_code ec;
            std::filesystem::create_directories(dir, ec);
            g_log_path = dir / "togglecore_guard.log";
        } catch (...) {
            g_log_path = std::filesystem::path(L"C:/temp/togglecore_guard.log");
        }
    });
}

static void RotateIfNeeded(std::ofstream& ofs) {
    try {
        ofs.flush();
        ofs.close();
        std::error_code ec;
        auto sz = std::filesystem::file_size(g_log_path, ec);
        constexpr uintmax_t kMaxSize = 256 * 1024; // 256 KB
        if (!ec && sz > kMaxSize) {
            auto rotated = g_log_path;
            rotated += L".1";
            std::filesystem::remove(rotated, ec);
            std::filesystem::rename(g_log_path, rotated, ec);
        }
    } catch (...) { /* ignore */ }
}

static void AppendGuardLog(const std::string& line) {
    InitGuardLogPathOnce();
    std::lock_guard<std::mutex> lk(g_log_mtx);
    try {
        std::ofstream ofs(g_log_path, std::ios::out | std::ios::app | std::ios::binary);
        if (!ofs) return;
        // Timestamp
        auto now = std::chrono::system_clock::now();
        auto t = std::chrono::system_clock::to_time_t(now);
        std::tm tm{};
        localtime_s(&tm, &t);
        ofs << std::put_time(&tm, "%Y-%m-%d %H:%M:%S") << " | " << line << "\n";
        RotateIfNeeded(ofs);
    } catch (...) { /* ignore */ }
}

static void LogStackTrace(uint64_t count) {
    void* backtrace[16] = {0};
    USHORT frames = RtlCaptureStackBackTrace(0, 16, backtrace, nullptr);
    HMODULE hX4 = GetModuleHandleW(L"X4.exe");
    const auto base = reinterpret_cast<uintptr_t>(hX4);
    std::ostringstream oss;
    oss << "ctx==nullptr stack (count=" << count << ")";
    AppendGuardLog(oss.str());
    for (USHORT i = 0; i < frames; ++i) {
        auto addr = reinterpret_cast<uintptr_t>(backtrace[i]);
        std::ostringstream ln;
        if (base) {
            if (addr >= base) {
                ln << "  [" << i << "] X4+0x" << std::hex << (addr - base);
            } else {
                ln << "  [" << i << "] 0x" << std::hex << addr;
            }
        } else {
            ln << "  [" << i << "] 0x" << std::hex << addr;
        }
        AppendGuardLog(ln.str());
    }
}

static uintptr_t __fastcall ToggleCore_Hook(void* self, void* ctx, void* out_param, void* a4) {
    // Early boot safety: block hooks during game startup until ready
    if (!g_game_ready.load()) {
        uint64_t early_count = ++g_early_boot_blocks;
        if (early_count <= 5 || (early_count % 50) == 0) {
            printf("[ToggleCoreGuard] Early boot block #%llu (game not ready)\n", (unsigned long long)early_count);
            std::ostringstream msg;
            msg << "Early boot block #" << early_count << " (game not ready) self=" << self << " ctx=" << ctx;
            AppendGuardLog(msg.str());
        }
        // Safe early return - don't touch out_param during early boot
        return static_cast<uintptr_t>(0);
    }

    // Null context guard (post-boot)
    if (!ctx) {
        uint64_t count = ++g_togglecore_null_count;
        printf("[ToggleCoreGuard] ctx==nullptr triggered (count=%llu)\n", (unsigned long long)count);
        // Log to file (all triggers), stack for first 10 and then every 100
        {
            std::ostringstream msg;
            msg << "ctx==nullptr triggered (count=" << count << ") self=" << self << " out_param=" << out_param;
            AppendGuardLog(msg.str());
        }
        if (count <= 10 || (count % 100) == 0) {
            LogStackTrace(count);
        }
        if ((count % 100) == 0) {
            printf("[ToggleCoreGuard] Summary: %llu null ctx occurrences so far\n", (unsigned long long)count);
        }
        return static_cast<uintptr_t>(0);
    }
    return Real_ToggleCore(self, ctx, out_param, a4);
}

bool InstallToggleCoreNullGuard() {
    HMODULE hX4 = GetModuleHandleW(L"X4.exe");
    if (!hX4) {
        printf("[ToggleCore] X4.exe module not found; skipping guard hook\n");
        return false;
    }

    auto target = reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(hX4) + 0x004C45E0);
    MH_STATUS st = MH_CreateHook((LPVOID)target, (LPVOID)&ToggleCore_Hook, reinterpret_cast<LPVOID*>(&Real_ToggleCore));
    if (st != MH_OK && st != MH_ERROR_ALREADY_CREATED) {
        printf("[ToggleCore] MH_CreateHook failed: %d\n", (int)st);
        return false;
    }
    st = MH_EnableHook((LPVOID)target);
    if (st != MH_OK && st != MH_ERROR_ENABLED) {
        printf("[ToggleCore] MH_EnableHook failed: %d\n", (int)st);
        return false;
    }
    printf("[ToggleCore] Guard hook installed at %p (early boot protection active)\n", target);
    return true;
}

void SetGameReady(bool ready) {
    g_game_ready.store(ready);
    if (ready) {
        printf("[ToggleCore] Game ready flag set - hook now accepting calls\n");
    } else {
        printf("[ToggleCore] Game ready flag cleared - hook now blocking calls\n");
    }
}
