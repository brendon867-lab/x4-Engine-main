#pragma once

#include <string>
#include <windows.h>
#include "ipc_common_simple.h"
#include <iostream>
#include <chrono>
#include <thread>

namespace x4::ipc {

class PipeClient {
public:
    explicit PipeClient(const std::string& pipe_name)
        : pipe_name_("\\\\.\\pipe\\" + pipe_name), pipe_handle_(INVALID_HANDLE_VALUE), connected_(false) {
    }
    
    ~PipeClient() {
        disconnect();
    }
    
    // Connection management
    bool connect(int timeout_ms = 5000) {
        if (connected_) {
            return true;
        }
        
        auto start_time = std::chrono::steady_clock::now();
        auto timeout_duration = std::chrono::milliseconds(timeout_ms);
        
        while (std::chrono::steady_clock::now() - start_time < timeout_duration) {
            pipe_handle_ = CreateFileA(
                pipe_name_.c_str(),
                GENERIC_READ | GENERIC_WRITE,
                0,
                nullptr,
                OPEN_EXISTING,
                0,
                nullptr
            );
            
            if (pipe_handle_ != INVALID_HANDLE_VALUE) {
                DWORD mode = PIPE_READMODE_MESSAGE;
                if (SetNamedPipeHandleState(pipe_handle_, &mode, nullptr, nullptr)) {
                    connected_ = true;
                    return true;
                } else {
                    CloseHandle(pipe_handle_);
                    pipe_handle_ = INVALID_HANDLE_VALUE;
                }
            }
            
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        
        return false;
    }
    
    void disconnect() {
        if (pipe_handle_ != INVALID_HANDLE_VALUE) {
            CloseHandle(pipe_handle_);
            pipe_handle_ = INVALID_HANDLE_VALUE;
        }
        connected_ = false;
    }
    
    bool is_connected() const { return connected_; }
    
    // Message sending/receiving - simplified implementation
    bool send_event(const Event& event) {
        if (!connected_) return false;
        
        // Convert event to JSON
        json j;
        j["type"] = event.type;
        j["data"] = event.data;
        j["timestamp"] = event.timestamp;
        j["priority"] = event.priority;
        j["source"] = event.source;
        j["entity_id"] = event.entity_id;
        j["entity_type"] = event.entity_type;
        j["event"] = event.event;
        j["payload"] = event.payload;
        
        return send_json(j);
    }
    
    bool send_json(const json& j) {
        if (!connected_) return false;
        
        std::string message = j.dump();
        return write_message(message);
    }
    
    bool receive_ack(json& ack, int timeout_ms = 1000) {
        if (!connected_) return false;
        
        std::string response;
        if (!read_message(response, timeout_ms)) {
            return false;
        }
        
        try {
            ack = json::parse(response);
            return true;
        } catch (const std::exception&) {
            return false;
        }
    }
    
private:
    bool write_message(const std::string& message) {
        if (pipe_handle_ == INVALID_HANDLE_VALUE) return false;
        
        DWORD bytes_written;
        BOOL success = WriteFile(
            pipe_handle_,
            message.c_str(),
            static_cast<DWORD>(message.length()),
            &bytes_written,
            nullptr
        );
        
        return success && bytes_written == message.length();
    }
    
    bool read_message(std::string& message, int timeout_ms) {
        if (pipe_handle_ == INVALID_HANDLE_VALUE) return false;
        
        char buffer[4096];
        DWORD bytes_read;
        
        BOOL success = ReadFile(
            pipe_handle_,
            buffer,
            sizeof(buffer) - 1,
            &bytes_read,
            nullptr
        );
        
        if (success && bytes_read > 0) {
            buffer[bytes_read] = '\0';
            message = std::string(buffer);
            return true;
        }
        
        return false;
    }
    
    std::string pipe_name_;
    HANDLE pipe_handle_;
    bool connected_;
};

} // namespace x4::ipc