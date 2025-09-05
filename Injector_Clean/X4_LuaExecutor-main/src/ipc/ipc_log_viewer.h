#pragma once

#include <string>
#include <vector>
#include <atomic>
#include <mutex>

namespace x4::ipc {

class IPCLogViewer {
public:
    IPCLogViewer();
    ~IPCLogViewer();

    // Start background tailing thread (no-op if already running)
    void start();
    // Stop background thread and release resources
    void stop();
    bool is_running() const { return running_.load(); }

    // Render UI into current ImGui context. Call from the menu render path.
    void render_ui();

    // Optional override directory
    void set_save_directory(const std::string& dir) { save_dir_ = dir; }
    
    // Get current status info for display
    std::string get_current_log_path() const { return current_log_path_; }
    std::string get_save_directory() const { return save_dir_; }
    int get_line_count() const { std::lock_guard<std::mutex> lk(lines_mutex_); return static_cast<int>(lines_.size()); }

private:
    void thread_main();
    std::string find_latest_log();

    std::atomic<bool> running_{false};
    std::atomic<bool> thread_join_requested_{false};
    mutable std::mutex lines_mutex_;
    std::vector<std::string> lines_;
    std::string save_dir_;
    std::string current_log_path_;
    unsigned int max_lines_{2000};
    void* thread_handle_{nullptr};
};

} // namespace x4::ipc
