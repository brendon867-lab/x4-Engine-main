#include "ipc_log_viewer.h"
#include <thread>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <imgui.h>
#include "ipc_file_logger.h"

namespace x4::ipc {

IPCLogViewer::IPCLogViewer() {
}

IPCLogViewer::~IPCLogViewer() {
    stop();
}

static std::string read_last_path(const std::string& path) {
    std::ifstream ifs(path);
    if (!ifs) return std::string();
    std::stringstream ss;
    ss << ifs.rdbuf();
    return ss.str();
}

std::string IPCLogViewer::find_latest_log() {
    namespace fs = std::filesystem;
    std::vector<fs::path> candidates;

    if (!save_dir_.empty()) {
        try {
            if (fs::exists(save_dir_)) {
                for (auto &p : fs::directory_iterator(save_dir_)) {
                    if (p.is_regular_file() && p.path().extension() == ".log") candidates.push_back(p.path());
                }
            }
        } catch (...) {}
    }

    // %TEMP% fallback
    try {
        auto tmp = fs::temp_directory_path() / "X4_IPC_Logs";
        if (fs::exists(tmp)) {
            for (auto &p : fs::directory_iterator(tmp)) {
                if (p.is_regular_file() && p.path().extension() == ".log") candidates.push_back(p.path());
            }
        }
    } catch (...) {}

    if (candidates.empty()) return std::string();

    std::sort(candidates.begin(), candidates.end(), [](const fs::path&a, const fs::path&b){
        return fs::last_write_time(a) > fs::last_write_time(b);
    });

    current_log_path_ = candidates.front().string();
    return current_log_path_;
}

void IPCLogViewer::thread_main() {
    running_ = true;
    thread_join_requested_ = false;

    std::string path = find_latest_log();
    if (path.empty()) {
        running_ = false;
        return;
    }

    std::ifstream ifs(path, std::ios::in);
    if (!ifs) { running_ = false; return; }

    // Read existing content (load last max_lines_) then seek to end to tail new lines
    std::string line;
    try {
        std::vector<std::string> existing;
        ifs.clear();
        ifs.seekg(0, std::ios::beg);
        while (std::getline(ifs, line)) {
            existing.push_back(line);
        }

        if (!existing.empty()) {
            std::lock_guard<std::mutex> lk(lines_mutex_);
            size_t start = 0;
            if (existing.size() > max_lines_) start = existing.size() - max_lines_;
            for (size_t i = start; i < existing.size(); ++i) {
                lines_.push_back(existing[i]);
            }
        }

        // Now move to end to begin tailing new lines
        ifs.clear();
        ifs.seekg(0, std::ios::end);
    } catch (...) {
        // If reading fails, continue to tail from end
        ifs.clear();
        ifs.seekg(0, std::ios::end);
    }

    while (!thread_join_requested_) {
        while (std::getline(ifs, line)) {
            std::lock_guard<std::mutex> lk(lines_mutex_);
            lines_.push_back(line);
            if (lines_.size() > max_lines_) lines_.erase(lines_.begin());
        }
        // If EOF, sleep briefly and clear eof state
        ifs.clear();
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
    }

    running_ = false;
}

void IPCLogViewer::start() {
    if (running_) return;
    thread_join_requested_ = false;

    // If there is no existing log file, try enabling IPC logging in-process
    try {
        std::string found = find_latest_log();
        if (found.empty()) {
            // If a save dir was configured in UI, set it for the file logger as well
            if (!save_dir_.empty()) {
                x4::ipc::enable_ipc_logging("x4_injector");
                // Also set save directory on the global logger if available
                if (x4::ipc::g_ipc_logger) {
                    x4::ipc::g_ipc_logger->set_save_directory(save_dir_);
                }
            } else {
                x4::ipc::enable_ipc_logging("x4_injector");
            }

            // Give logger a moment to create the initial session file
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }
    } catch (...) {}

    // spawn thread
    std::thread t([this]() { this->thread_main(); });
    t.detach();
}

void IPCLogViewer::stop() {
    if (!running_) return;
    thread_join_requested_ = true;
    // allow thread to notice the flag
    std::this_thread::sleep_for(std::chrono::milliseconds(350));
}

void IPCLogViewer::render_ui() {
    // Status bar
    ImGui::Text("Save Directory: %s", save_dir_.empty() ? "(auto-detect)" : save_dir_.c_str());
    ImGui::Text("Current Log: %s", current_log_path_.empty() ? "(none found)" : current_log_path_.c_str());
    ImGui::Text("Status: %s | Lines: %d", running_ ? "Tailing" : "Stopped", get_line_count());
    
    ImGui::Separator();
    
    // Scrollable log content
    ImGui::BeginChild("IPCLogContent", ImVec2(0, 0), true, ImGuiWindowFlags_HorizontalScrollbar);

    std::lock_guard<std::mutex> lk(lines_mutex_);
    for (const auto &l : lines_) {
        // Color-code different log types
        if (l.find("ERROR") != std::string::npos) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.4f, 0.4f, 1.0f)); // Red
        } else if (l.find("handshake") != std::string::npos || l.find("Connected") != std::string::npos) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.4f, 1.0f, 0.4f, 1.0f)); // Green
        } else if (l.find("filename") != std::string::npos || l.find("FILE_") != std::string::npos) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.4f, 0.8f, 1.0f, 1.0f)); // Blue
        } else {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f)); // White
        }
        
        ImGui::TextUnformatted(l.c_str());
        ImGui::PopStyleColor();
    }

    // Auto-scroll to bottom if we have new content
    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) {
        ImGui::SetScrollHereY(1.0f);
    }

    ImGui::EndChild();
}

} // namespace x4::ipc
