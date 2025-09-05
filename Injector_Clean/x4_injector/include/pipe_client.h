#pragma once

#include "ipc_common.h"
#include <windows.h>
#include <atomic>

namespace x4::ipc {

class PipeClient {
public:
    explicit PipeClient(const std::string& pipe_name);
    ~PipeClient();
    
    // Connection management
    bool connect(int timeout_ms = 5000);
    void disconnect();
    bool is_connected() const { return connected_; }
    
    // Message sending/receiving
    bool send_event(const Event& event);
    bool send_json(const json& j);
    bool receive_ack(json& ack, int timeout_ms = 1000);
    
    // Event handling
    void set_error_callback(ErrorCallback callback) { error_callback_ = callback; }
    
private:
    bool read_message(Message& message, int timeout_ms);
    bool write_message(const Message& message);
    
    std::string pipe_name_;
    HANDLE pipe_handle_;
    std::atomic<bool> connected_{false};
    ErrorCallback error_callback_;
};

} // namespace x4::ipc