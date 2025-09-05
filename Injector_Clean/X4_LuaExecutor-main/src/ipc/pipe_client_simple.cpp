#include "pipe_client_simple.h"
#include <iostream>
#include <chrono>
#include <thread>
#include <functional>
#include <fstream>
#include <filesystem>

namespace x4::ipc {

PipeClient::PipeClient(const std::string& pipe_name) 
    : pipe_name_("\\\\.\\pipe\\" + pipe_name), pipe_handle_(INVALID_HANDLE_VALUE), connected_(false) {
}

PipeClient::~PipeClient() {
    disconnect();
}

bool PipeClient::connect(int timeout_ms) {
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
            // Ensure byte read mode to match server
            DWORD mode = PIPE_READMODE_BYTE;
            if (SetNamedPipeHandleState(pipe_handle_, &mode, nullptr, nullptr)) {
                connected_ = true;
                fprintf(stderr, "[IPC Client] Connected to pipe %s\n", pipe_name_.c_str());
                return true;
            } else {
                CloseHandle(pipe_handle_);
                pipe_handle_ = INVALID_HANDLE_VALUE;
            }
        }
        // Diagnostic: report why CreateFile failed and wait briefly for the pipe
        DWORD err = GetLastError();
        fprintf(stderr, "[IPC Client] CreateFile failed, err=%u\n", err);

        // If pipe not found or busy, wait for it with a short timeout
        if (err == ERROR_FILE_NOT_FOUND || err == ERROR_PIPE_BUSY) {
            // Wait up to 500ms for a pipe instance to become available
            BOOL waited = WaitNamedPipeA(pipe_name_.c_str(), 500);
            (void)waited; // best-effort
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    
    return false;
}

void PipeClient::disconnect() {
    if (pipe_handle_ != INVALID_HANDLE_VALUE) {
        CloseHandle(pipe_handle_);
        pipe_handle_ = INVALID_HANDLE_VALUE;
    }
    connected_ = false;
}

bool PipeClient::send_event(const Event& event) {
    if (!connected_) return false;
    
    // Convert event to JSON
    json j;
    j["type"] = event.type;
    j["data"] = event.data;
    j["timestamp"] = event.timestamp;
    j["priority"] = event.priority;
    
    return send_json(j);
}

bool PipeClient::send_json(const json& j) {
    if (!connected_) return false;
    
    std::string message = j.dump();

    // Mirror outgoing JSON to a local log so we can inspect all attempted sends
    try {
        char* envv = nullptr;
        size_t envSize = 0;
        std::string dir;
        if (_dupenv_s(&envv, &envSize, "X4_IPC_SAVE_DIR") == 0 && envv != nullptr) {
            dir = std::string(envv);
            free(envv);
        }
        if (dir.empty()) {
            dir = "C:\\Users\\brend\\Documents\\GitHub\\Injector\\temp";
        }
        std::filesystem::create_directories(dir);
        std::string logPath = dir + "\\outgoing_ipc.log";
        std::ofstream ofs(logPath, std::ios::app);
        if (ofs) {
            auto now = std::chrono::system_clock::now();
            auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
            ofs << ms << " " << message << std::endl;
            ofs.close();
        }
    } catch (...) {
        // best-effort, don't interfere with sending
    }

    return write_message(message);
}

bool PipeClient::receive_ack(json& ack, int timeout_ms) {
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

bool PipeClient::write_message(const std::string& message) {
    if (pipe_handle_ == INVALID_HANDLE_VALUE) return false;

    // Write 4-byte little-endian length prefix followed by the message data
    uint32_t msg_len = static_cast<uint32_t>(message.size());
    uint8_t len_buf[4];
    len_buf[0] = static_cast<uint8_t>(msg_len & 0xFF);
    len_buf[1] = static_cast<uint8_t>((msg_len >> 8) & 0xFF);
    len_buf[2] = static_cast<uint8_t>((msg_len >> 16) & 0xFF);
    len_buf[3] = static_cast<uint8_t>((msg_len >> 24) & 0xFF);

    DWORD bytes_written = 0;
    BOOL ok = WriteFile(pipe_handle_, len_buf, 4, &bytes_written, nullptr);
    if (!ok || bytes_written != 4) {
        fprintf(stderr, "[IPC Client] Failed to write length prefix, err=%u\n", GetLastError());
        return false;
    }

    ok = WriteFile(pipe_handle_, message.c_str(), static_cast<DWORD>(message.size()), &bytes_written, nullptr);
    if (!ok || bytes_written != message.size()) {
        fprintf(stderr, "[IPC Client] Failed to write payload, err=%u\n", GetLastError());
        return false;
    }
    return true;
}

bool PipeClient::read_message(std::string& message, int timeout_ms) {
    if (pipe_handle_ == INVALID_HANDLE_VALUE) return false;

    // Read 4-byte length prefix
    uint8_t len_buf[4];
    DWORD bytes_read = 0;
    BOOL ok = ReadFile(pipe_handle_, len_buf, 4, &bytes_read, nullptr);
    if (!ok || bytes_read != 4) {
        fprintf(stderr, "[IPC Client] Failed to read length prefix, err=%u\n", GetLastError());
        return false;
    }

    uint32_t msg_len = len_buf[0] | (len_buf[1] << 8) | (len_buf[2] << 16) | (len_buf[3] << 24);
    if (msg_len == 0) {
        message.clear();
        return true;
    }

    std::string buf;
    buf.resize(msg_len);
    ok = ReadFile(pipe_handle_, &buf[0], msg_len, &bytes_read, nullptr);
    if (!ok || bytes_read != msg_len) {
        fprintf(stderr, "[IPC Client] Failed to read payload (%u bytes expected), read=%u err=%u\n", msg_len, bytes_read, GetLastError());
        return false;
    }
    message = std::move(buf);
    return true;
}

} // namespace x4::ipc