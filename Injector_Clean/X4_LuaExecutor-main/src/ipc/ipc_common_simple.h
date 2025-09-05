#pragma once

#include <string>
#include <nlohmann/json.hpp>
#include <functional>

namespace x4::ipc {

using json = nlohmann::json;

// Event structure matching what the injector expects
struct Event {
    std::string type;
    json data;
    std::string timestamp;
    int priority = 0;
    
    // Additional fields expected by injector
    std::string source;
    std::string entity_id;
    std::string entity_type;
    std::string event;
    json payload;
};

// Simple message structure
struct Message {
    json content;
    
    static Message from_event(const Event& event) {
        Message msg;
        msg.content["type"] = event.type;
        msg.content["data"] = event.data;
        msg.content["timestamp"] = event.timestamp;
        msg.content["priority"] = event.priority;
        
        // Handle injector-specific fields
        msg.content["source"] = event.source;
        msg.content["entity_id"] = event.entity_id;
        msg.content["entity_type"] = event.entity_type;
        msg.content["event"] = event.event;
        msg.content["payload"] = event.payload;
        return msg;
    }
    
    std::string serialize() const {
        return content.dump();
    }
    
    static Message deserialize(const std::string& data) {
        Message msg;
        msg.content = json::parse(data);
        return msg;
    }
};

// Error callback type
using ErrorCallback = std::function<void(const std::string&)>;

} // namespace x4::ipc