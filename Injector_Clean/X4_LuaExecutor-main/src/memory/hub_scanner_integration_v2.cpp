#include "hub_scanner_integration_v2.h"
#include <iostream>
#include <string>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include "hub_scanner_api.h"

namespace x4 {
namespace memory {

HubScannerIntegration::HubScannerIntegration() {
}

HubScannerIntegration::~HubScannerIntegration() {
    Shutdown();
}

bool HubScannerIntegration::Initialize() {
    if (initialized_) {
        return true;
    }

    try {
        // Initialize scanner with default configuration
        HubScannerConfig config;
        config.enabled = false;               // Start disabled for safety
        config.console_logging_enabled = true; // Enable console logging for debugging
        config.logging_enabled = false;
        config.ipc_enabled = false;           // Start with IPC disabled
        config.max_objects_per_frame = 25;    // Conservative limit
        config.log_file_path = "hub_scanner.log";
        config.ipc_pipe_name = "X4_AI_Pipe";

        // Optional env var to allow enabling scanning explicitly
        char* envv = nullptr; size_t envSize = 0;
        if (_dupenv_s(&envv, &envSize, "X4_HUB_SCANNER_ENABLE") == 0 && envv) {
            std::string v(envv); free(envv);
            std::transform(v.begin(), v.end(), v.begin(), [](unsigned char c){ return std::tolower(c); });
            if (v == "1" || v == "true" || v == "yes") {
                config.enabled = true;
            }
        }

        HubScanner_Initialize(&config);
        std::cout << "[HubScanner] Configuration applied (scanner starts disabled for safety)" << std::endl;

        initialized_ = true;
        std::cout << "[HubScanner] Initialized successfully" << std::endl;
        return true;
        
    } catch (const std::exception& e) {
        std::cout << "[HubScanner] Exception during initialization: " << e.what() << std::endl;
        return false;
    } catch (...) {
        std::cout << "[HubScanner] Unknown exception during initialization" << std::endl;
        return false;
    }
}

void HubScannerIntegration::Shutdown() {
    if (!initialized_) {
        return;
    }

    HubScanner_Shutdown();
    initialized_ = false;
    std::cout << "[HubScanner] Shutdown complete" << std::endl;
}

void HubScannerIntegration::EnableConsoleLogging(bool enable) {
    HubScannerConfig config{}; HubScanner_GetConfig(&config); config.console_logging_enabled = enable; HubScanner_SetConfig(&config);
}

void HubScannerIntegration::EnableFileLogging(bool enable, const std::string& file_path) {
    HubScannerConfig config{}; HubScanner_GetConfig(&config); config.logging_enabled = enable; if (!file_path.empty()) config.log_file_path = file_path; HubScanner_SetConfig(&config);
}

void HubScannerIntegration::EnableIPCStreaming(bool enable, const std::string& pipe_name) {
    HubScannerConfig config{}; HubScanner_GetConfig(&config); config.ipc_enabled = enable; if (!pipe_name.empty()) config.ipc_pipe_name = pipe_name; HubScanner_SetConfig(&config);
}

void HubScannerIntegration::SetMaxObjectsPerFrame(uint32_t max_objects) {
    HubScannerConfig config{}; HubScanner_GetConfig(&config); config.max_objects_per_frame = max_objects; HubScanner_SetConfig(&config);
}

bool HubScannerIntegration::IsActive() const {
    return HubScanner_IsInitialized() && HubScanner_IsHookInstalled();
}

uint64_t HubScannerIntegration::GetFrameCount() const {
    return HubScanner_GetFrameCount();
}

uint64_t HubScannerIntegration::GetTotalObjects() const {
    return HubScanner_GetTotalObjects();
}

uint64_t HubScannerIntegration::GetHookAddress() const {
    return HubScanner_GetHookAddress();
}

void HubScannerIntegration::TriggerTestDump() {
    // No direct C API for TriggerDump in this shim; consider adding if needed.
    std::cout << "[HubScanner] TriggerTestDump not available via C API" << std::endl;
}

} // namespace memory
} // namespace x4