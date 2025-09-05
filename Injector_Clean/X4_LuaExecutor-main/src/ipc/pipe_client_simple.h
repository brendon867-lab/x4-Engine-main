#pragma once

#include <string>
#include <windows.h>
#include "ipc_common_simple.h"

namespace x4::ipc {

class PipeClient {
public:
    explicit PipeClient(const std::string& pipe_name);
    ~PipeClient();
    
    // Connection management
    bool connect(int timeout_ms = 5000);
    void disconnect();
    bool is_connected() const { return connected_; }
    
    // Message sending/receiving - simplified implementation
    bool send_event(const Event& event);
    bool send_json(const json& j);
    bool receive_ack(json& ack, int timeout_ms = 1000);
    
private:
    bool write_message(const std::string& message);
    bool read_message(std::string& message, int timeout_ms);
    
    std::string pipe_name_;
    HANDLE pipe_handle_;
    bool connected_;
};

} // namespace x4::ipc