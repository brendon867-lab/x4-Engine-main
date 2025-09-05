#include "telemetry_collector.h"
#include "telemetry_config.h"
#include "logging.h"
#include <chrono>
#include <thread>
#include <nlohmann/json.hpp>
#include <spdlog/spdlog.h>

using namespace std::chrono_literals;

namespace x4::injector {

// Global instance
TelemetryCollector* g_telemetryCollector = nullptr;

TelemetryCollector::TelemetryCollector()
    : maxBatchSize_(32)
    , maxQueueSize_(1000)
    , droppedCount_(0)
    , connected_(false) {
}

TelemetryCollector::~TelemetryCollector() {
    shutdown();
}

bool TelemetryCollector::initialize() {
    injector_log("TelemetryCollector::initialize starting");
    
    try {
        pipeClient_ = std::make_unique<x4::ipc::PipeClient>("X4_AI_Pipe");
        
        // Try to connect with retry
        if (!pipeClient_->connect(5000)) {
            injector_log("TelemetryCollector: failed to connect to AI engine");
            return false;
        }
        
        connected_ = true;
        injector_log("TelemetryCollector: successfully connected to AI engine");
        
        // Start background flush thread
        std::thread([this]() {
            while (connected_) {
                std::this_thread::sleep_for(200ms);
                flushBatch();
            }
        }).detach();
        
        return true;
    }
    catch (const std::exception& e) {
        injector_log(std::string("TelemetryCollector::initialize exception: ") + e.what());
        return false;
    }
}

void TelemetryCollector::shutdown() {
    injector_log("TelemetryCollector::shutdown");
    connected_ = false;
    
    // Flush any remaining telemetry
    flushBatch();
    
    if (pipeClient_) {
        pipeClient_->disconnect();
        pipeClient_.reset();
    }
}

bool TelemetryCollector::pushEntitySnapshot(const std::string& jsonData) {
    return pushTelemetryData(jsonData, "EntitySnapshot");
}

bool TelemetryCollector::pushPlayerState(const std::string& jsonData) {
    return pushTelemetryData(jsonData, "PlayerState");
}

bool TelemetryCollector::pushGameEvent(const std::string& jsonData) {
    return pushTelemetryData(jsonData, "GameEvent");
}

bool TelemetryCollector::pushEconomicData(const std::string& jsonData) {
    return pushTelemetryData(jsonData, "EconomicData");
}

bool TelemetryCollector::pushTelemetryData(const std::string& jsonData, const std::string& dataType) {
    if (!connected_) {
        injector_log("TelemetryCollector: not connected, dropping " + dataType);
        return false;
    }
    
    try {
        // Validate JSON
        auto json = nlohmann::json::parse(jsonData);
        
        // Add metadata
        json["type"] = dataType;
        json["timestamp_us"] = std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
        
        // Check queue capacity
        if (telemetryQueue_.size() >= maxQueueSize_) {
            ++droppedCount_;
            injector_log("TelemetryCollector: queue full, dropping " + dataType + " (dropped: " + std::to_string(droppedCount_) + ")");
            return false;
        }
        
        // Add to queue
        telemetryQueue_.push_back(json.dump());
        
        // Auto-flush if batch is full
        if (telemetryQueue_.size() >= maxBatchSize_) {
            flushBatch();
        }
        
        return true;
    }
    catch (const std::exception& e) {
        injector_log(std::string("TelemetryCollector::pushTelemetryData exception: ") + e.what());
        return false;
    }
}

bool TelemetryCollector::enqueueRaw(const std::string& rawJson) {
    if (!connected_) {
        injector_log("TelemetryCollector: not connected, dropping raw telemetry");
        return false;
    }

    try {
        if (telemetryQueue_.size() >= maxQueueSize_) {
            ++droppedCount_;
            injector_log(std::string("TelemetryCollector: queue full, dropping raw telemetry (dropped: ") + std::to_string(droppedCount_) + ")");
            return false;
        }

        telemetryQueue_.push_back(rawJson);

        if (telemetryQueue_.size() >= maxBatchSize_) {
            flushBatch();
        }

        return true;
    } catch (const std::exception& e) {
        injector_log(std::string("TelemetryCollector::enqueueRaw exception: ") + e.what());
        return false;
    } catch (...) {
        injector_log("TelemetryCollector::enqueueRaw unknown exception");
        return false;
    }
}

bool TelemetryCollector::flushBatch() {
    if (telemetryQueue_.empty() || !connected_) {
        return true;
    }
    
    try {
        // Create batch message
        nlohmann::json batch;
        batch["type"] = "TelemetryBatch";
        batch["items"] = telemetryQueue_;
        batch["timestamp_us"] = std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
        
        std::string batchJson = batch.dump();
        
        // Send batch
        if (pipeClient_->send_json(nlohmann::json::parse(batchJson))) {
            injector_log("TelemetryCollector: sent batch of " + std::to_string(telemetryQueue_.size()) + " items");
            telemetryQueue_.clear();
            return true;
        } else {
            injector_log("TelemetryCollector: failed to send batch");
            return false;
        }
    }
    catch (const std::exception& e) {
        injector_log(std::string("TelemetryCollector::flushBatch exception: ") + e.what());
        return false;
    }
}

void TelemetryCollector::setBatchSize(size_t maxItems) {
    maxBatchSize_ = maxItems;
}

void TelemetryCollector::setFlushInterval(unsigned intervalMs) {
    // This would be implemented with a configurable timer
    (void)intervalMs;
}

void TelemetryCollector::setMaxQueueSize(size_t maxSize) {
    maxQueueSize_ = maxSize;
}

bool TelemetryCollector::isConnected() const {
    return connected_;
}

size_t TelemetryCollector::getQueueSize() const {
    return telemetryQueue_.size();
}

size_t TelemetryCollector::getDroppedCount() const {
    return droppedCount_;
}

// C-style export functions implementation
extern "C" {

bool Injector_InitTelemetry() {
    if (!g_telemetryCollector) {
        g_telemetryCollector = new TelemetryCollector();
    }
    return g_telemetryCollector->initialize();
}

bool Injector_PushTelemetry(const char* jsonData) {
    if (!g_telemetryCollector || !jsonData) return false;
    // Use enqueueRaw for a fast, non-parsing enqueue path from injected contexts
    return g_telemetryCollector->enqueueRaw(std::string(jsonData));
}

bool Injector_PushEntitySnapshot(const char* jsonData) {
    if (!g_telemetryCollector || !jsonData) return false;
    return g_telemetryCollector->pushEntitySnapshot(jsonData);
}

bool Injector_PushPlayerState(const char* jsonData) {
    if (!g_telemetryCollector || !jsonData) return false;
    return g_telemetryCollector->pushPlayerState(jsonData);
}

bool Injector_PushGameEvent(const char* jsonData) {
    if (!g_telemetryCollector || !jsonData) return false;
    return g_telemetryCollector->pushGameEvent(jsonData);
}

bool Injector_FlushTelemetry() {
    if (!g_telemetryCollector) return false;
    return g_telemetryCollector->flushBatch();
}

bool Injector_IsTelemetryConnected() {
    return g_telemetryCollector && g_telemetryCollector->isConnected();
}

size_t Injector_GetTelemetryQueueSize() {
    return g_telemetryCollector ? g_telemetryCollector->getQueueSize() : 0;
}

} // extern "C"

} // namespace x4::injector
