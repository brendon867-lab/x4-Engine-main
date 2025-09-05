#pragma once
#include <string>
#include <memory>
#include <functional>
#include "pipe_client_simple.h"

namespace x4::injector {

class TelemetryCollector {
public:
    TelemetryCollector();
    ~TelemetryCollector();

    // Initialize the collector and connect to the AI engine
    bool initialize();
    
    // Shutdown and cleanup
    void shutdown();

    // Core telemetry collection methods
    bool pushEntitySnapshot(const std::string& jsonData);
    bool pushPlayerState(const std::string& jsonData);
    bool pushGameEvent(const std::string& jsonData);
    bool pushEconomicData(const std::string& jsonData);

    // Batch telemetry for performance
    bool flushBatch();

    // Configuration
    void setBatchSize(size_t maxItems);
    void setFlushInterval(unsigned intervalMs);
    void setMaxQueueSize(size_t maxSize);

    // Status
    bool isConnected() const;
    size_t getQueueSize() const;
    size_t getDroppedCount() const;

    // Lightweight enqueue that accepts raw JSON string without parsing.
    // Safe to call from injected/game threads; it will perform minimal work
    // and return quickly.
    bool enqueueRaw(const std::string& rawJson);

private:
    std::unique_ptr<x4::ipc::PipeClient> pipeClient_;
    std::vector<std::string> telemetryQueue_;
    size_t maxBatchSize_;
    size_t maxQueueSize_;
    size_t droppedCount_;
    bool connected_;
    
    // Internal methods
    bool pushTelemetryData(const std::string& jsonData, const std::string& dataType);
    bool sendTelemetryBatch();
    void processCommand(const std::string& command);
};

// Global instance for Lua access
extern TelemetryCollector* g_telemetryCollector;

// C-style export functions for Lua
extern "C" {
    // Initialize telemetry system
    __declspec(dllexport) bool Injector_InitTelemetry();
    
    // Push telemetry data from Lua
    __declspec(dllexport) bool Injector_PushTelemetry(const char* jsonData);
    
    // Push specific telemetry types
    __declspec(dllexport) bool Injector_PushEntitySnapshot(const char* jsonData);
    __declspec(dllexport) bool Injector_PushPlayerState(const char* jsonData);
    __declspec(dllexport) bool Injector_PushGameEvent(const char* jsonData);
    
    // Flush any pending telemetry
    __declspec(dllexport) bool Injector_FlushTelemetry();
    
    // Get status
    __declspec(dllexport) bool Injector_IsTelemetryConnected();
    __declspec(dllexport) size_t Injector_GetTelemetryQueueSize();
}

} // namespace x4::injector
