#pragma once

#include "ipc_common.h"
#include <windows.h>
#include <memory>
#include <atomic>
#include <thread>

namespace x4::ipc {

class PipeServer {
public:
    explicit PipeServer(const std::string& pipe_name, int max_clients = 4);
    ~PipeServer();
    
    // Server control
    bool start();
    void stop();
    bool is_running() const { return running_; }
    
    // Event handling
    void set_message_callback(MessageCallback callback) { message_callback_ = callback; }
    void set_json_message_callback(JsonMessageCallback callback) { json_message_callback_ = callback; }
    void set_error_callback(ErrorCallback callback) { error_callback_ = callback; }
    
    // Send to all clients
    void broadcast_event(const Event& event);
    
private:
    struct ClientConnection {
        HANDLE pipe_handle = INVALID_HANDLE_VALUE;
        std::thread thread;
        std::atomic<bool> active{false};
        int client_id = 0;
    };
    
    void client_thread(std::shared_ptr<ClientConnection> client);
    bool read_message(HANDLE pipe, Message& message);
    bool write_message(HANDLE pipe, const Message& message);
    void handle_client_message(int client_id, const Message& message);
    
    std::string pipe_name_;
    int max_clients_;
    std::atomic<bool> running_{false};
    
    std::vector<std::shared_ptr<ClientConnection>> clients_;
    MessageCallback message_callback_;
    JsonMessageCallback json_message_callback_;
    ErrorCallback error_callback_;
};

} // namespace x4::ipc