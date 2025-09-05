#pragma once

#include <string>
#include <fstream>
#include <memory>
#include <atomic>
#include <mutex>
#include <chrono>

namespace x4::ipc {

/**
 * Simple file logger for IPC messages
 * Logs JSON messages with timestamps to rotating log files
 */
class IPCFileLogger {
public:
    explicit IPCFileLogger(const std::string& base_filename = "x4_ipc");
    ~IPCFileLogger();
    
    // Enable/disable logging
    void enable(bool enabled = true);
    bool is_enabled() const { return enabled_; }
    
    // Log a message with direction indicator
    void log_message(const std::string& direction, const std::string& json_content);
    void log_event(const std::string& event_type, const std::string& details);
    void log_error(const std::string& error_message);
    
    // Set maximum log file size before rotation (bytes)
    void set_max_file_size(size_t max_size) { max_file_size_ = max_size; }
    
    // Set maximum number of rotated log files to keep
    void set_max_files(int max_files) { max_files_ = max_files; }
    // Set a custom directory for logs and saved incoming files
    void set_save_directory(const std::string& dir) { log_directory_ = dir; }
    
private:
    void rotate_log_if_needed();
    void open_log_file();
    std::string get_timestamp();
    std::string get_log_path(int rotation = 0);
    
    std::string base_filename_;
    std::string log_directory_;
    std::unique_ptr<std::ofstream> log_file_;
    std::mutex log_mutex_;
    std::atomic<bool> enabled_{false};
    size_t max_file_size_{10 * 1024 * 1024}; // 10MB default
    int max_files_{5}; // Keep 5 rotated files
    size_t current_file_size_{0};
};

// Global logger instance (optional convenience)
extern std::unique_ptr<IPCFileLogger> g_ipc_logger;

// Convenience functions
void enable_ipc_logging(const std::string& base_filename = "x4_ipc");
void disable_ipc_logging();
void log_ipc_message(const std::string& direction, const std::string& json_content);
void log_ipc_event(const std::string& event_type, const std::string& details);
void log_ipc_error(const std::string& error_message);

// Environment variable: `X4_IPC_SAVE_DIR` can be set to override default log/save directory.

} // namespace x4::ipc