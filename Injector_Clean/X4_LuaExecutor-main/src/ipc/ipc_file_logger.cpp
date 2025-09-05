#include "ipc_file_logger.h"
#include <filesystem>
#include <sstream>
#include <iomanip>
#include <cstdlib>

#ifdef _WIN32
#include <windows.h>
#include <shlobj.h>
#endif

namespace x4::ipc {

// Global logger instance
std::unique_ptr<IPCFileLogger> g_ipc_logger = nullptr;

IPCFileLogger::IPCFileLogger(const std::string& base_filename) 
    : base_filename_(base_filename) {
    
    // Default log directory: %TEMP%\X4_IPC_Logs on Windows or /tmp/X4_IPC_Logs on other OS
#ifdef _WIN32
    char temp_path[MAX_PATH];
    if (GetTempPathA(MAX_PATH, temp_path) != 0) {
        log_directory_ = std::string(temp_path) + "X4_IPC_Logs";
    } else {
        log_directory_ = "C:\\Temp\\X4_IPC_Logs";
    }
#else
    log_directory_ = "/tmp/X4_IPC_Logs";
#endif

    // Allow overriding the log/save directory via environment variable `X4_IPC_SAVE_DIR`.
    // If set and valid, use that directory instead of the default.
    size_t dirSize = 0;
    char* dirEnv = nullptr;
    errno_t dirErr = _dupenv_s(&dirEnv, &dirSize, "X4_IPC_SAVE_DIR");
    if (dirErr == 0 && dirEnv != nullptr && dirEnv[0] != '\0') {
        try {
            // Use the environment-provided path as-is
            log_directory_ = std::string(dirEnv);
        } catch (...) {
            // ignore and keep default
        }
        free(dirEnv);
        // If a save dir was explicitly provided via env, auto-enable logging
        try {
            enable(true);
        } catch (...) {
            // ignore
        }
    }
    
    // Create log directory if it doesn't exist
    try {
        std::filesystem::create_directories(log_directory_);
    } catch (...) {
        // Fallback to current directory
        log_directory_ = ".";
    }
    
    // Check environment variable to auto-enable logging
    size_t requiredSize;
    char* enable_env = nullptr;
    errno_t err = _dupenv_s(&enable_env, &requiredSize, "X4_IPC_LOGGING");
    
    if (err == 0 && enable_env != nullptr) {
        if (std::string(enable_env) == "1" || std::string(enable_env) == "true") {
            enable(true);
        }
        free(enable_env);
    }
}

IPCFileLogger::~IPCFileLogger() {
    if (log_file_ && log_file_->is_open()) {
        log_file_->close();
    }
}

void IPCFileLogger::enable(bool enabled) {
    enabled_ = enabled;
    if (enabled_) {
        std::lock_guard<std::mutex> lock(log_mutex_);
        if (!log_file_ || !log_file_->is_open()) {
            open_log_file();
        }
        // Create a marker file to indicate logging is enabled
    try {
#ifdef _WIN32
        std::string marker = log_directory_ + "\\ipc_enabled.txt";
#else
        std::string marker = log_directory_ + "/ipc_enabled.txt";
#endif
            std::ofstream m(marker);
            if (m) {
                m << "IPC logging enabled at " << get_timestamp() << std::endl;
                m.close();
            }
        } catch (...) {
            // ignore marker write errors
        }
    } else {
        std::lock_guard<std::mutex> lock(log_mutex_);
        if (log_file_ && log_file_->is_open()) {
            log_file_->close();
            log_file_.reset();
        }
    }
}

void IPCFileLogger::log_message(const std::string& direction, const std::string& json_content) {
    if (!enabled_) return;
    
    std::lock_guard<std::mutex> lock(log_mutex_);
    
    if (!log_file_ || !log_file_->is_open()) {
        open_log_file();
    }
    
    if (log_file_ && log_file_->is_open()) {
        std::string timestamp = get_timestamp();
        std::string log_line = timestamp + " [" + direction + "] " + json_content + "\n";
        
        *log_file_ << log_line;
        log_file_->flush();
        
        current_file_size_ += log_line.length();
        rotate_log_if_needed();
    }
}

void IPCFileLogger::log_event(const std::string& event_type, const std::string& details) {
    if (!enabled_) return;
    
    std::lock_guard<std::mutex> lock(log_mutex_);
    
    if (!log_file_ || !log_file_->is_open()) {
        open_log_file();
    }
    
    if (log_file_ && log_file_->is_open()) {
        std::string timestamp = get_timestamp();
        std::string log_line = timestamp + " [EVENT:" + event_type + "] " + details + "\n";
        
        *log_file_ << log_line;
        log_file_->flush();
        
        current_file_size_ += log_line.length();
        rotate_log_if_needed();
    }
}

void IPCFileLogger::log_error(const std::string& error_message) {
    if (!enabled_) return;
    
    std::lock_guard<std::mutex> lock(log_mutex_);
    
    if (!log_file_ || !log_file_->is_open()) {
        open_log_file();
    }
    
    if (log_file_ && log_file_->is_open()) {
        std::string timestamp = get_timestamp();
        std::string log_line = timestamp + " [ERROR] " + error_message + "\n";
        
        *log_file_ << log_line;
        log_file_->flush();
        
        current_file_size_ += log_line.length();
        rotate_log_if_needed();
    }
}

void IPCFileLogger::rotate_log_if_needed() {
    if (current_file_size_ < max_file_size_) return;
    
    // Close current log file
    if (log_file_) {
        log_file_->close();
        log_file_.reset();
    }
    
    // Rotate existing files
    for (int i = max_files_ - 1; i > 0; --i) {
        std::string old_path = get_log_path(i - 1);
        std::string new_path = get_log_path(i);
        
        try {
            if (std::filesystem::exists(old_path)) {
                std::filesystem::rename(old_path, new_path);
            }
        } catch (...) {
            // Ignore rotation errors
        }
    }
    
    // Open new log file
    current_file_size_ = 0;
    open_log_file();
}

void IPCFileLogger::open_log_file() {
    std::string log_path = get_log_path(0);
    log_file_ = std::make_unique<std::ofstream>(log_path, std::ios::app);
    
    if (log_file_ && log_file_->is_open()) {
        // Write session header
        std::string timestamp = get_timestamp();
        *log_file_ << "\n" << timestamp << " [SESSION] IPC logging started\n";
        log_file_->flush();
    }
}

std::string IPCFileLogger::get_timestamp() {
    auto now = std::chrono::system_clock::now();
    auto time_t = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()) % 1000;
    
    struct tm timeinfo;
    localtime_s(&timeinfo, &time_t);
    
    std::stringstream ss;
    ss << std::put_time(&timeinfo, "%Y-%m-%d %H:%M:%S");
    ss << "." << std::setfill('0') << std::setw(3) << ms.count();
    
    return ss.str();
}

std::string IPCFileLogger::get_log_path(int rotation) {
    std::string filename = base_filename_;
    if (rotation > 0) {
        filename += "_" + std::to_string(rotation);
    }
    filename += ".log";
    
    return log_directory_ + 
#ifdef _WIN32
        "\\" + 
#else
        "/" + 
#endif
        filename;
}

// Convenience functions
void enable_ipc_logging(const std::string& base_filename) {
    if (!g_ipc_logger) {
        g_ipc_logger = std::make_unique<IPCFileLogger>(base_filename);
    }
    g_ipc_logger->enable(true);
}

void disable_ipc_logging() {
    if (g_ipc_logger) {
        g_ipc_logger->enable(false);
    }
}

void log_ipc_message(const std::string& direction, const std::string& json_content) {
    if (g_ipc_logger) {
        g_ipc_logger->log_message(direction, json_content);
    }
}

void log_ipc_event(const std::string& event_type, const std::string& details) {
    if (g_ipc_logger) {
        g_ipc_logger->log_event(event_type, details);
    }
}

void log_ipc_error(const std::string& error_message) {
    if (g_ipc_logger) {
        g_ipc_logger->log_error(error_message);
    }
}

} // namespace x4::ipc