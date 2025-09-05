#define NOMINMAX
#include "pipe_client.h"
#include <iostream>
#include <chrono>
#include <thread>
#include <algorithm>

namespace x4::ipc {

PipeClient::PipeClient(const std::string& pipe_name)
    : pipe_name_(pipe_name), pipe_handle_(INVALID_HANDLE_VALUE) {
}

PipeClient::~PipeClient() {
    disconnect();
}

bool PipeClient::connect(int timeout_ms) {
    if (connected_) return true;

    std::string full_pipe_name = "\\\\.\\pipe\\" + pipe_name_;

    // Retry loop with exponential backoff until timeout_ms expires
    auto start = std::chrono::steady_clock::now();
    int attempt_delay = 50; // initial delay (ms)

    while (true) {
        // Try a quick wait for the pipe and then open it
        if (WaitNamedPipeA(full_pipe_name.c_str(), 100)) {
            pipe_handle_ = CreateFileA(
                full_pipe_name.c_str(),
                GENERIC_READ | GENERIC_WRITE,
                0,
                nullptr,
                OPEN_EXISTING,
                0,
                nullptr
            );

            if (pipe_handle_ != INVALID_HANDLE_VALUE) {
                // Best-effort: request byte read mode (server created pipes in byte mode)
                DWORD mode = PIPE_READMODE_BYTE;
                if (!SetNamedPipeHandleState(pipe_handle_, &mode, nullptr, nullptr)) {
                    if (error_callback_) {
                        error_callback_("Warning: failed to set pipe mode; continuing");
                    }
                }

                connected_ = true;
                return true;
            }
        }

        // Check timeout
        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - start).count();
        if (elapsed >= timeout_ms) {
            if (error_callback_) error_callback_("Failed to connect to pipe within timeout: " + pipe_name_);
            return false;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(attempt_delay));
        attempt_delay = (std::min)(1000, attempt_delay * 2);
    }
}

void PipeClient::disconnect() {
    if (pipe_handle_ != INVALID_HANDLE_VALUE) {
        CloseHandle(pipe_handle_);
        pipe_handle_ = INVALID_HANDLE_VALUE;
    }
    connected_ = false;
}

bool PipeClient::send_event(const Event& event) {
    if (!connected_) {
        return false;
    }
    
    try {
        json j = event_to_json(event);
        return send_json(j);
    } catch (const std::exception& e) {
        if (error_callback_) {
            error_callback_("Failed to serialize event: " + std::string(e.what()));
        }
        return false;
    }
}

bool PipeClient::send_json(const json& j) {
    if (!connected_) {
        return false;
    }
    
    try {
        Message message = Message::from_json(j);
        return write_message(message);
    } catch (const std::exception& e) {
        if (error_callback_) {
            error_callback_("Failed to send JSON: " + std::string(e.what()));
        }
        return false;
    }
}

bool PipeClient::receive_ack(json& ack, int timeout_ms) {
    if (!connected_) {
        return false;
    }
    
    Message message;
    if (!read_message(message, timeout_ms)) {
        return false;
    }
    
    try {
        ack = message.to_json();
        return true;
    } catch (const std::exception& e) {
        if (error_callback_) {
            error_callback_("Failed to parse ACK: " + std::string(e.what()));
        }
        return false;
    }
}

bool PipeClient::read_message(Message& message, int timeout_ms) {
    if (!connected_) {
        return false;
    }
    // Wait for the 4-byte length prefix to become available using PeekNamedPipe
    auto start = std::chrono::steady_clock::now();
    DWORD bytes_available = 0;

    while (true) {
        if (!PeekNamedPipe(pipe_handle_, nullptr, 0, nullptr, &bytes_available, nullptr)) {
            if (error_callback_) error_callback_("PeekNamedPipe failed while waiting for length");
            return false;
        }
        if (bytes_available >= sizeof(uint32_t)) break;

        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - start).count();
        if (elapsed >= timeout_ms) {
            if (error_callback_) error_callback_("Read timeout waiting for message length");
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }

    // Read length prefix
    uint32_t length = 0;
    DWORD bytes_read = 0;
    if (!ReadFile(pipe_handle_, &length, sizeof(length), &bytes_read, nullptr) || bytes_read != sizeof(length)) {
        if (error_callback_) error_callback_("Failed to read message length");
        return false;
    }

    if (length == 0 || length > MAX_MESSAGE_SIZE) {
        if (error_callback_) error_callback_("Invalid message length: " + std::to_string(length));
        return false;
    }

    // Wait for full payload availability
    start = std::chrono::steady_clock::now();
    while (true) {
        if (!PeekNamedPipe(pipe_handle_, nullptr, 0, nullptr, &bytes_available, nullptr)) {
            if (error_callback_) error_callback_("PeekNamedPipe failed while waiting for payload");
            return false;
        }
        if (bytes_available >= length) break;

        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - start).count();
        if (elapsed >= timeout_ms) {
            if (error_callback_) error_callback_("Read timeout waiting for message payload");
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }

    message.data.resize(length);
    if (!ReadFile(pipe_handle_, message.data.data(), length, &bytes_read, nullptr) || bytes_read != length) {
        if (error_callback_) error_callback_("Failed to read message data");
        return false;
    }

    return true;
}

bool PipeClient::write_message(const Message& message) {
    if (!connected_) {
        return false;
    }
    
    // Serialize the message
    auto serialized = message.serialize();
    
    // Write the entire serialized message (length prefix + data)
    DWORD bytes_written;
    if (!WriteFile(pipe_handle_, serialized.data(), static_cast<DWORD>(serialized.size()), &bytes_written, nullptr)) {
        if (error_callback_) {
            error_callback_("Failed to write message");
        }
        return false;
    }
    
    if (bytes_written != serialized.size()) {
        if (error_callback_) {
            error_callback_("Incomplete message write");
        }
        return false;
    }
    
    // Flush the pipe to ensure data is sent immediately
    FlushFileBuffers(pipe_handle_);
    
    return true;
}

} // namespace x4::ipc