#pragma once

#include "hub_scanner_v2.h"

namespace x4 {
namespace memory {

// Integration wrapper for the HUB scanner
class HubScannerIntegration {
public:
    HubScannerIntegration();
    ~HubScannerIntegration();

    // Initialize and start scanning
    bool Initialize();
    void Shutdown();

    // Configuration
    void EnableConsoleLogging(bool enable);
    void EnableFileLogging(bool enable, const std::string& file_path = "");
    void EnableIPCStreaming(bool enable, const std::string& pipe_name = "X4_AI_Pipe");
    void SetMaxObjectsPerFrame(uint32_t max_objects);

    // Status
    bool IsActive() const;
    uint64_t GetFrameCount() const;
    uint64_t GetTotalObjects() const;
    uint64_t GetHookAddress() const;

    // Manual trigger for testing
    void TriggerTestDump();

private:
    bool initialized_ = false;
};

} // namespace memory
} // namespace x4