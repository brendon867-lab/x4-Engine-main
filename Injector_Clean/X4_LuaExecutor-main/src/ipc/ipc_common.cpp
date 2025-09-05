#include "ipc_common.h"
#include <iomanip>
#include <sstream>
#include <chrono>

namespace x4::ipc {

// Event implementation
json Event::to_json() const {
    return json{
        {"timestamp", timestamp},
        {"source", source},
        {"entity_id", entity_id},
        {"entity_type", entity_type},
        {"event", event},
        {"payload", payload}
    };
}

Event Event::from_json(const json& j) {
    Event evt;
    evt.timestamp = j.value("timestamp", "");
    evt.source = j.value("source", "");
    evt.entity_id = j.value("entity_id", "");
    evt.entity_type = j.value("entity_type", "");
    evt.event = j.value("event", "");
    evt.payload = j.value("payload", json::object());
    return evt;
}

// Message implementation
Message Message::from_json(const json& j) {
    Message msg;
    std::string json_str = j.dump();
    msg.data.assign(json_str.begin(), json_str.end());
    return msg;
}

Message Message::from_event(const Event& event) {
    return from_json(event.to_json());
}

json Message::to_json() const {
    std::string json_str(data.begin(), data.end());
    return json::parse(json_str);
}

std::vector<uint8_t> Message::serialize() const {
    std::vector<uint8_t> result;
    
    // 4-byte length prefix (little-endian)
    uint32_t length = static_cast<uint32_t>(data.size());
    result.resize(4 + data.size());
    
    result[0] = static_cast<uint8_t>(length & 0xFF);
    result[1] = static_cast<uint8_t>((length >> 8) & 0xFF);
    result[2] = static_cast<uint8_t>((length >> 16) & 0xFF);
    result[3] = static_cast<uint8_t>((length >> 24) & 0xFF);
    
    // Copy JSON data
    std::copy(data.begin(), data.end(), result.begin() + 4);
    
    return result;
}

Message Message::deserialize(const std::vector<uint8_t>& buffer) {
    if (buffer.size() < 4) {
        throw std::runtime_error("Buffer too small for length prefix");
    }
    
    // Read length prefix
    uint32_t length = buffer[0] | 
                     (buffer[1] << 8) | 
                     (buffer[2] << 16) | 
                     (buffer[3] << 24);
    
    if (buffer.size() < 4 + length) {
        throw std::runtime_error("Buffer too small for message data");
    }
    
    Message msg;
    msg.data.assign(buffer.begin() + 4, buffer.begin() + 4 + length);
    
    return msg;
}

json event_to_json(const Event& event) {
    return event.to_json();
}

Event json_to_event(const json& j) {
    return Event::from_json(j);
}

} // namespace x4::ipc