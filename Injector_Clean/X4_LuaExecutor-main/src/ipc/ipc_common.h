#pragma once

#include <string>
#include <vector>
#include <functional>
#include <memory>
#include <chrono>
#include <nlohmann/json.hpp>

namespace x4::ipc {

using json = nlohmann::json;

// Event schema matching Python implementation
struct Event {
    std::string timestamp;
    std::string source;        // "md"|"lua"|"mem"|"game_log"
    std::string entity_id;
    std::string entity_type;   // "ship"|"station"|"missile"|etc
    std::string event;         // "order_issued"|"target_acquired"|etc
    json payload;
    
    // Convert to/from JSON
    json to_json() const;
    static Event from_json(const json& j);
};

// IPC message framing (4-byte length prefix + UTF-8 JSON)
struct Message {
    std::vector<uint8_t> data;
    
    static Message from_json(const json& j);
    static Message from_event(const Event& event);
    json to_json() const;
    
    // Serialize for wire transmission
    std::vector<uint8_t> serialize() const;
    static Message deserialize(const std::vector<uint8_t>& buffer);
};

// Connection state and error codes
enum class ConnectionState {
    Disconnected,
    Connecting,
    Connected,
    Error
};

enum class IpcError {
    None,
    ConnectionFailed,
    ReadTimeout,
    WriteTimeout,
    InvalidData,
    PipeNotFound,
    AccessDenied
};

// Callback types
using MessageCallback = std::function<void(const Event& event)>;
using JsonMessageCallback = std::function<void(const json& message, json& response)>;
using ErrorCallback = std::function<void(const std::string& message)>;

// Constants
const uint32_t MAX_MESSAGE_SIZE = 1024 * 1024; // 1MB max message size

// Utility functions
json event_to_json(const Event& event);
Event json_to_event(const json& j);

} // namespace x4::ipc