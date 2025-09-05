#pragma once
#include <windows.h>
#include <string>
#include <fstream>
#include <ctime>
#include <iomanip>
#include <spdlog/spdlog.h>

inline void injector_log(const std::string& msg) {
    spdlog::info("[injector] {}", msg);
    std::string withNL = msg + "\n";
    OutputDebugStringA(withNL.c_str());
}

inline void injector_log(const std::string& level, const std::string& msg) {
    spdlog::info("[injector][{}] {}", level, msg);
    std::string withNL = "[" + level + "] " + msg + "\n";
    OutputDebugStringA(withNL.c_str());
}

// Write a lightweight timestamped message to a temp file for early init diagnostics
inline void injector_log_to_temp(const std::string& msg) {
    try {
        char tempPath[MAX_PATH] = {0};
        if (GetTempPathA(MAX_PATH, tempPath) == 0) return;
        std::string p = std::string(tempPath) + "x4_injector_debug.log";
        std::ofstream ofs(p, std::ios::app);
        if (!ofs) return;
        auto now = std::time(nullptr);
        ofs << std::put_time(std::localtime(&now), "%Y-%m-%d %H:%M:%S") << " - " << msg << std::endl;
        ofs.flush();
    } catch(...) {}
}

// Simple stub used by integrated DLL build to accept telemetry pushes from other modules.
inline void Injector_PushTelemetry(const char* json) {
    // No-op stub for build time; real implementation provided elsewhere in runtime builds
    (void)json;
}
