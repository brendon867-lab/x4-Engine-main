#include "pipe_server.h"
#include <spdlog/spdlog.h>
#include <iostream>

namespace x4::ipc {

PipeServer::PipeServer(const std::string& pipe_name, int max_clients) 
    : pipe_name_(pipe_name), max_clients_(max_clients) {
    clients_.reserve(max_clients);
}

PipeServer::~PipeServer() {
    stop();
}

bool PipeServer::start() {
    if (running_) {
        return true;
    }
    
    running_ = true;
    
    // Create pipe instances for clients
    for (int i = 0; i < max_clients_; ++i) {
        auto client = std::make_shared<ClientConnection>();
        client->client_id = i;
        
        std::string full_pipe_name = "\\\\.\\pipe\\" + pipe_name_;
        
        // Retry CreateNamedPipe in case of transient ERROR_PIPE_BUSY
        const int max_attempts = 5;
        int attempt = 0;
        while (attempt < max_attempts) {
            client->pipe_handle = CreateNamedPipeA(
                full_pipe_name.c_str(),
                PIPE_ACCESS_DUPLEX,
                PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
                max_clients_,
                65536,  // Out buffer size
                65536,  // In buffer size
                0,      // Default timeout
                nullptr // Default security
            );

            if (client->pipe_handle != INVALID_HANDLE_VALUE) {
                break;
            }

            DWORD err = GetLastError();
            // ERROR_PIPE_BUSY (231) means existing instances are busy; wait and retry
            if (err == ERROR_PIPE_BUSY) {
                spdlog::warn("CreateNamedPipe attempt {} got ERROR_PIPE_BUSY, retrying...", attempt);
                std::this_thread::sleep_for(std::chrono::milliseconds(200 * (attempt + 1)));
                ++attempt;
                continue;
            }

            // Non-transient error
            spdlog::error("Failed to create named pipe instance {}: {}", i, err);
            if (error_callback_) {
                error_callback_("Failed to create pipe instance: " + std::to_string(err));
            }
            break;
        }

        if (client->pipe_handle == INVALID_HANDLE_VALUE) {
            // Move on to next instance
            continue;
        }
        
        client->active = true;
        client->thread = std::thread(&PipeServer::client_thread, this, client);
        clients_.push_back(client);
        
        spdlog::info("Created pipe instance {} for client connections", i);
    }
    
    spdlog::info("Pipe server started: {} with {} instances", pipe_name_, clients_.size());
    return !clients_.empty();
}

void PipeServer::stop() {
    if (!running_) {
        return;
    }
    
    running_ = false;
    
    // Stop all client threads
    for (auto& client : clients_) {
        client->active = false;
        
        if (client->pipe_handle != INVALID_HANDLE_VALUE) {
            CloseHandle(client->pipe_handle);
            client->pipe_handle = INVALID_HANDLE_VALUE;
        }
        
        if (client->thread.joinable()) {
            client->thread.join();
        }
    }
    
    clients_.clear();
    spdlog::info("Pipe server stopped");
}

void PipeServer::broadcast_event(const Event& event) {
    if (!running_) {
        return;
    }
    
    Message msg = Message::from_event(event);
    
    for (auto& client : clients_) {
        if (client->active && client->pipe_handle != INVALID_HANDLE_VALUE) {
            write_message(client->pipe_handle, msg);
        }
    }
}

void PipeServer::client_thread(std::shared_ptr<ClientConnection> client) {
    spdlog::info("Client thread {} waiting for connection...", client->client_id);
    
    try {
        // Wait for client connection
        BOOL connected = ConnectNamedPipe(client->pipe_handle, nullptr);
        if (!connected && GetLastError() != ERROR_PIPE_CONNECTED) {
            spdlog::error("Client {} connection failed: {}", client->client_id, GetLastError());
            return;
        }
        
        spdlog::info("Client {} connected", client->client_id);
        
        // Handle messages from this client
        while (client->active && running_) {
            Message message;
            if (read_message(client->pipe_handle, message)) {
                handle_client_message(client->client_id, message);
            } else {
                // Read failed, client probably disconnected
                break;
            }
        }
        
    } catch (const std::exception& e) {
        spdlog::error("Client {} thread error: {}", client->client_id, e.what());
        if (error_callback_) {
            error_callback_(e.what());
        }
    }
    
    spdlog::info("Client {} disconnected", client->client_id);
    client->active = false;
}

bool PipeServer::read_message(HANDLE pipe, Message& message) {
    // Read 4-byte length prefix
    uint8_t length_buffer[4];
    DWORD bytes_read = 0;
    
    if (!ReadFile(pipe, length_buffer, 4, &bytes_read, nullptr) || bytes_read != 4) {
        return false;
    }
    
    // Parse length
    uint32_t message_length = length_buffer[0] | 
                             (length_buffer[1] << 8) | 
                             (length_buffer[2] << 16) | 
                             (length_buffer[3] << 24);
    
    if (message_length > 1024 * 1024) { // 1MB limit
        spdlog::error("Message too large: {} bytes", message_length);
        return false;
    }
    
    // Read message data
    std::vector<uint8_t> buffer(message_length);
    if (!ReadFile(pipe, buffer.data(), message_length, &bytes_read, nullptr) || 
        bytes_read != message_length) {
        return false;
    }
    
    // Reconstruct full message buffer
    std::vector<uint8_t> full_buffer(4 + message_length);
    std::copy(length_buffer, length_buffer + 4, full_buffer.begin());
    std::copy(buffer.begin(), buffer.end(), full_buffer.begin() + 4);
    
    message = Message::deserialize(full_buffer);
    return true;
}

bool PipeServer::write_message(HANDLE pipe, const Message& message) {
    auto serialized = message.serialize();
    DWORD bytes_written = 0;
    
    if (!WriteFile(pipe, serialized.data(), static_cast<DWORD>(serialized.size()), 
                   &bytes_written, nullptr)) {
        return false;
    }
    
    return bytes_written == serialized.size();
}

void PipeServer::handle_client_message(int client_id, const Message& message) {
    try {
        json j = message.to_json();
        
        spdlog::info("Received message from client {}: {}", client_id, j.dump());
        
        json response = {
            {"status", "ok"},
            {"client_id", client_id}
        };
        
        // Handle with JSON callback if available
        if (json_message_callback_) {
            json_message_callback_(j, response);
        } else if (message_callback_) {
            // Convert to Event and use event callback
            Event event = json_to_event(j);
            message_callback_(event);
        }
        
        // Send response back to client
        Message response_msg = Message::from_json(response);
        
        auto& client = clients_[client_id];
        if (client->active) {
            write_message(client->pipe_handle, response_msg);
        }
        
    } catch (const std::exception& e) {
        spdlog::error("Error handling message from client {}: {}", client_id, e.what());
        if (error_callback_) {
            error_callback_(e.what());
        }
    }
}

} // namespace x4::ipc