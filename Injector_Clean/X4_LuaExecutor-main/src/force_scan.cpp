#include "force_scan.h"
#include "ipc/ipc_file_logger.h"
#include "memory/game_data_extractor.h"
#include <filesystem>
#include <thread>
#include <chrono>
#include <nlohmann/json.hpp>
#include <set>
#include <algorithm>
#include <mutex>
#include <optional>
#include <fstream>

// External shutdown flag from dllmain.cpp
extern std::atomic<bool> g_shutting_down;

static std::atomic<bool> g_forceScanActive{false};
static std::atomic<bool> g_batchScanActive{false};
static std::atomic<bool> g_filteredBatchScanActive{false};
static std::atomic<bool> g_filteredFullScanActive{false};

// Runtime scan filter (loaded from temp/scan_filter.json)
struct ScanFilter {
    std::set<std::string> extensions; // lowercase with leading dot
    std::vector<std::string> include_substrings; // filename contains
    std::vector<std::string> exclude_substrings; // filename contains -> exclude
    uint64_t max_size_bytes = 0; // 0 = no limit
    bool enabled = false;
};

static ScanFilter g_scanFilter;
static std::mutex g_scanFilterMutex;
static std::optional<std::filesystem::file_time_type> g_scanFilterMtime;
static std::atomic<uint64_t> g_scanFilterMatched{0};
static std::atomic<uint64_t> g_scanFilterFiltered{0};
static std::atomic<bool> g_scanFilterForceDisable{false};

// Forward declaration (defined later in file)
static void reload_scan_filter_if_needed();

void GetScanFilterStats(uint64_t &matched, uint64_t &filtered) {
    matched = g_scanFilterMatched.load();
    filtered = g_scanFilterFiltered.load();
}

void ResetScanFilterStats() {
    g_scanFilterMatched = 0;
    g_scanFilterFiltered = 0;
}

void SetScanFilterEnabled(bool enabled) {
    g_scanFilterForceDisable = !enabled;
}

bool GetScanFilterEnabled() {
    return !g_scanFilterForceDisable.load();
}

bool ScanFilterDryRun(uint64_t &total, uint64_t &matched, uint64_t &exExt, uint64_t &exInc, uint64_t &exExc, uint64_t &exSize) {
    total = matched = exExt = exInc = exExc = exSize = 0;
    try {
        // reload filter to ensure latest
        reload_scan_filter_if_needed();
        std::filesystem::path cfgRoot("C:/Program Files (x86)/Steam/steamapps/common/X4 Foundations");
        char* saveEnv = nullptr; size_t saveSize = 0;
        if (_dupenv_s(&saveEnv, &saveSize, "X4_IPC_SAVE_DIR") == 0 && saveEnv && saveEnv[0] != '\0') {
            cfgRoot = std::filesystem::path(saveEnv);
            free(saveEnv);
        }
        ScanFilter local;
        {
            std::lock_guard<std::mutex> lk(g_scanFilterMutex);
            local = g_scanFilter;
        }
        if (!local.enabled || g_scanFilterForceDisable.load()) return true; // no filtering active
        if (!std::filesystem::exists(cfgRoot)) return true;
        for (auto it = std::filesystem::recursive_directory_iterator(cfgRoot); it != std::filesystem::recursive_directory_iterator(); ++it) {
            try {
                if (!it->is_regular_file()) continue;
                total++;
                auto p = it->path();
                auto extension = p.extension().string();
                std::transform(extension.begin(), extension.end(), extension.begin(), ::tolower);
                std::string fname_lower = p.filename().string();
                std::transform(fname_lower.begin(), fname_lower.end(), fname_lower.begin(), ::tolower);
                if (!local.extensions.empty()) {
                    if (local.extensions.find(extension) == local.extensions.end()) { exExt++; continue; }
                }
                bool excluded = false;
                for (auto &ex : local.exclude_substrings) { if (fname_lower.find(ex) != std::string::npos) { exExc++; excluded = true; break; } }
                if (excluded) continue;
                if (!local.include_substrings.empty()) {
                    bool ok = false; for (auto &inc : local.include_substrings) { if (fname_lower.find(inc) != std::string::npos) { ok = true; break; } }
                    if (!ok) { exInc++; continue; }
                }
                if (local.max_size_bytes > 0) {
                    try { auto sz = std::filesystem::file_size(p); if (sz > local.max_size_bytes) { exSize++; continue; } } catch(...) { continue; }
                }
                matched++;
            } catch(...) { continue; }
        }
        return true;
    } catch(...) { return false; }
}

static void reload_scan_filter_if_needed() {
    std::filesystem::path cfg("C:/Users/brend/Documents/GitHub/Injector/temp/scan_filter.json");
    // Allow override via environment variable X4_IPC_SCAN_FILTER
    try {
        char* envPath = nullptr; size_t envSize = 0;
        if (_dupenv_s(&envPath, &envSize, "X4_IPC_SCAN_FILTER") == 0 && envPath && envPath[0] != '\0') {
            cfg = std::filesystem::path(std::string(envPath));
            free(envPath);
        }
    } catch(...) {}
    try {
        if (!std::filesystem::exists(cfg)) return;
        auto mtime = std::filesystem::last_write_time(cfg);
        std::lock_guard<std::mutex> lk(g_scanFilterMutex);
        if (g_scanFilterMtime && (*g_scanFilterMtime) == mtime) return; // no change
        // load
        std::ifstream fh(cfg);
        if (!fh) return;
        nlohmann::json j;
        fh >> j;
        ScanFilter f;
        if (j.contains("extensions") && j["extensions"].is_array()) {
            for (auto &e : j["extensions"]) {
                if (!e.is_string()) continue;
                std::string s = e.get<std::string>();
                if (s.size() > 0 && s[0] != '.') s = std::string(".") + s;
                std::transform(s.begin(), s.end(), s.begin(), ::tolower);
                f.extensions.insert(s);
            }
        }
        if (j.contains("include_substrings") && j["include_substrings"].is_array()) {
            for (auto &it : j["include_substrings"]) if (it.is_string()) f.include_substrings.push_back(it.get<std::string>());
        }
        if (j.contains("exclude_substrings") && j["exclude_substrings"].is_array()) {
            for (auto &it : j["exclude_substrings"]) if (it.is_string()) f.exclude_substrings.push_back(it.get<std::string>());
        }
        if (j.contains("max_size_bytes") && j["max_size_bytes"].is_number_unsigned()) {
            f.max_size_bytes = j["max_size_bytes"].get<uint64_t>();
        }
        f.enabled = true;
        g_scanFilter = std::move(f);
        g_scanFilterMtime = mtime;
        try { x4::ipc::log_ipc_event("scan", "scan_filter_reloaded"); } catch(...) {}
    } catch (...) {
        // ignore
    }
}

void TriggerForceScan() {
    if (g_shutting_down.load()) {
        printf("[ForceScan] Skipping scan - shutdown in progress\n");
        return;
    }
    if (g_forceScanActive.exchange(true)) {
        try { x4::ipc::log_ipc_event("scan", "force_scan_already_running"); } catch(...) {}
        return;
    }
    std::thread([](){
        try {
            // Double-check shutdown flag in thread
            if (g_shutting_down.load()) {
                g_forceScanActive = false;
                return;
            }
            using namespace std::chrono;
            x4::ipc::log_ipc_event("scan", "scan_all_started");

            // Initialize memory extraction if not already done
            x4::memory::initialize_memory_extraction();
            
            // Trigger memory scan first
            x4::memory::trigger_full_scan();

            std::vector<std::filesystem::path> roots;
            // prefer explicit save dir
            char* saveEnv = nullptr;
            size_t saveSize = 0;
            if (_dupenv_s(&saveEnv, &saveSize, "X4_IPC_SAVE_DIR") == 0 && saveEnv != nullptr && saveEnv[0] != '\0') {
                roots.emplace_back(std::string(saveEnv));
                free(saveEnv);
            }
            roots.emplace_back("C:\\Users\\brend\\Documents\\GitHub\\Injector\\temp");
            roots.emplace_back("C:\\Program Files (x86)\\Steam\\steamapps\\common\\X4 Foundations");

            size_t max_files = 50000;
            size_t scanned = 0;

            for (auto &r : roots) {
                try {
                    if (!std::filesystem::exists(r)) continue;
                    for (auto it = std::filesystem::recursive_directory_iterator(r); it != std::filesystem::recursive_directory_iterator(); ++it) {
                        try {
                            if (it->is_regular_file()) {
                                auto p = it->path();
                                nlohmann::json j = {
                                    {"type", "scan"},
                                    {"path", p.string()},
                                    {"size", (uint64_t)std::filesystem::file_size(p)},
                                    {"timestamp", (uint64_t)duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count()}
                                };
                                try { x4::ipc::log_ipc_message("out", j.dump()); } catch(...) {}
                                scanned++;
                                if (scanned >= max_files) break;
                            }
                        } catch (...) { continue; }
                    }
                } catch (...) { continue; }
                if (scanned >= max_files) break;
            }

            nlohmann::json endj = { {"type","scan_summary"}, {"scanned", scanned}, {"timestamp", (uint64_t)duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count()} };
            x4::ipc::log_ipc_message("out", endj.dump());
            x4::ipc::log_ipc_event("scan", "scan_all_finished");
        } catch (const std::exception& e) {
            try { x4::ipc::log_ipc_error(std::string("ForceScanEverything error: ") + e.what()); } catch(...) {}
        } catch (...) {
            try { x4::ipc::log_ipc_error("ForceScanEverything unknown error"); } catch(...) {}
        }
        g_forceScanActive = false;
    }).detach();
}

void TriggerBatchScan(size_t batch_size) {
    if (g_shutting_down.load()) {
        try { x4::ipc::log_ipc_event("scan", "batch_scan_rejected_shutdown"); } catch(...) {}
        return;
    }
    if (g_batchScanActive.exchange(true)) {
        try { x4::ipc::log_ipc_event("scan", "batch_scan_already_running"); } catch(...) {}
        return;
    }
    std::thread([batch_size](){
        try {
            using namespace std::chrono;
            x4::ipc::log_ipc_event("scan", "batch_scan_started");

            // Initialize memory extraction if not already done (keeps parity with full scan)
            x4::memory::initialize_memory_extraction();

            // Trigger a focused memory scan first (keeps behavior consistent)
            x4::memory::trigger_full_scan();

            std::vector<std::filesystem::path> roots;
            char* saveEnv = nullptr;
            size_t saveSize = 0;
            if (_dupenv_s(&saveEnv, &saveSize, "X4_IPC_SAVE_DIR") == 0 && saveEnv != nullptr && saveEnv[0] != '\0') {
                roots.emplace_back(std::string(saveEnv));
                free(saveEnv);
            }
            roots.emplace_back("C:\\Users\\brend\\Documents\\GitHub\\Injector\\temp");
            roots.emplace_back("C:\\Program Files (x86)\\Steam\\steamapps\\common\\X4 Foundations");

            size_t scanned = 0;

            for (auto &r : roots) {
                try {
                    if (!std::filesystem::exists(r)) continue;
                    for (auto it = std::filesystem::recursive_directory_iterator(r); it != std::filesystem::recursive_directory_iterator(); ++it) {
                        try {
                            if (it->is_regular_file()) {
                                auto p = it->path();
                                nlohmann::json j = {
                                    {"type", "scan"},
                                    {"path", p.string()},
                                    {"size", (uint64_t)std::filesystem::file_size(p)},
                                    {"timestamp", (uint64_t)duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count()},
                                    {"batch_limit", batch_size}
                                };
                                try { x4::ipc::log_ipc_message("out", j.dump()); } catch(...) {}
                                scanned++;
                                if (scanned >= batch_size) break;
                            }
                        } catch (...) { continue; }
                    }
                } catch (...) { continue; }
                if (scanned >= batch_size) break;
            }

            nlohmann::json endj = { {"type","scan_summary"}, {"scanned", scanned}, {"batch_limit", batch_size}, {"timestamp", (uint64_t)duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count()} };
            x4::ipc::log_ipc_message("out", endj.dump());
            x4::ipc::log_ipc_event("scan", "batch_scan_finished");
        } catch (const std::exception& e) {
            try { x4::ipc::log_ipc_error(std::string("BatchScan error: ") + e.what()); } catch(...) {}
        } catch (...) {
            try { x4::ipc::log_ipc_error("BatchScan unknown error"); } catch(...) {}
        }
        g_batchScanActive = false;
    }).detach();
}

// Helper function to check if a file is useful based on extension and characteristics
bool is_useful_file(const std::filesystem::path& file_path) {
    // base useful extensions
    static const std::set<std::string> useful_extensions = {
        ".xml", ".json", ".lua", ".dat", ".cfg", ".ini", ".txt", 
        ".log", ".save", ".sav", ".dmp", ".mem", ".bin", ".exe", ".dll",
        ".zip", ".rar", ".7z", ".csv", ".tsv"
    };
    
    static const std::set<std::string> noise_patterns = {
        ".tmp", ".temp", ".cache", ".bak", ".old", ".~", 
        ".thumbs.db", ".ds_store", ".gitignore", ".gitkeep"
    };
    
    auto extension = file_path.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(), ::tolower);
    // reload filter if present
    reload_scan_filter_if_needed();
    {
        std::lock_guard<std::mutex> lk(g_scanFilterMutex);
    if (g_scanFilter.enabled && !g_scanFilterForceDisable.load()) {
            // if filter has extensions specified, require membership
            if (!g_scanFilter.extensions.empty()) {
                if (g_scanFilter.extensions.find(extension) == g_scanFilter.extensions.end()) {
                    g_scanFilterFiltered++;
                    return false;
                }
            }
            // exclude patterns
            std::string fname = file_path.filename().string();
            std::string fname_lower = fname;
            std::transform(fname_lower.begin(), fname_lower.end(), fname_lower.begin(), ::tolower);
            for (auto &ex : g_scanFilter.exclude_substrings) {
                if (fname_lower.find(ex) != std::string::npos) { g_scanFilterFiltered++; return false; }
            }
            // include substrings: if specified, require at least one
            if (!g_scanFilter.include_substrings.empty()) {
                bool ok = false;
                for (auto &inc : g_scanFilter.include_substrings) {
                    if (fname_lower.find(inc) != std::string::npos) { ok = true; break; }
                }
                if (!ok) { g_scanFilterFiltered++; return false; }
            }
            // size limit
            if (g_scanFilter.max_size_bytes > 0) {
                try {
                    auto sz = std::filesystem::file_size(file_path);
                    if (sz > g_scanFilter.max_size_bytes) { g_scanFilterFiltered++; return false; }
                } catch (...) { /* ignore size errors */ }
            }
            // passed filter
            g_scanFilterMatched++;
            return true;
        }
    }
    
    // Skip noise patterns
    for (const auto& pattern : noise_patterns) {
        if (extension.find(pattern) != std::string::npos) {
            return false;
        }
    }
    
    // Include useful extensions
    if (useful_extensions.find(extension) != useful_extensions.end()) { g_scanFilterMatched++; return true; }
    
    // Include files without extensions (could be save files or data)
    if (extension.empty()) {
        return true;
    }
    
    // Include files with game-related keywords in name
    auto filename_lower = file_path.filename().string();
    std::transform(filename_lower.begin(), filename_lower.end(), filename_lower.begin(), ::tolower);
    
    static const std::vector<std::string> game_keywords = {
        "x4", "save", "game", "ship", "station", "pilot", "sector", 
        "universe", "config", "mod", "extension", "data", "player"
    };
    
    for (const auto& keyword : game_keywords) {
        if (filename_lower.find(keyword) != std::string::npos) {
            return true;
        }
    }
    
    return false;
}

void TriggerFilteredBatchScan() {
    if (g_shutting_down.load()) {
        try { x4::ipc::log_ipc_event("scan", "filtered_batch_scan_rejected_shutdown"); } catch(...) {}
        return;
    }
    if (g_filteredBatchScanActive.exchange(true)) {
        try { x4::ipc::log_ipc_event("scan", "filtered_batch_scan_already_running"); } catch(...) {}
        return;
    }
    std::thread([](){
        try {
            using namespace std::chrono;
            x4::ipc::log_ipc_event("scan", "filtered_batch_scan_started");

            // Initialize memory extraction with focused scanning
            x4::memory::initialize_memory_extraction();
            
            // Trigger memory scan first (but with filters)
            x4::memory::trigger_full_scan();

            std::vector<std::filesystem::path> roots;
            char* saveEnv = nullptr;
            size_t saveSize = 0;
            if (_dupenv_s(&saveEnv, &saveSize, "X4_IPC_SAVE_DIR") == 0 && saveEnv != nullptr && saveEnv[0] != '\0') {
                roots.emplace_back(std::string(saveEnv));
                free(saveEnv);
            }
            roots.emplace_back("C:\\Users\\brend\\Documents\\GitHub\\Injector\\temp");
            roots.emplace_back("C:\\Program Files (x86)\\Steam\\steamapps\\common\\X4 Foundations");

            const size_t batch_size = 10000;
            size_t scanned = 0;
            size_t filtered_out = 0;

            for (auto &r : roots) {
                try {
                    if (!std::filesystem::exists(r)) continue;
                    for (auto it = std::filesystem::recursive_directory_iterator(r); it != std::filesystem::recursive_directory_iterator(); ++it) {
                        try {
                            if (it->is_regular_file()) {
                                auto p = it->path();
                                
                                // Apply filtering
                                if (!is_useful_file(p)) {
                                    filtered_out++;
                                    continue;
                                }
                                
                                nlohmann::json j = {
                                    {"type", "scan"},
                                    {"path", p.string()},
                                    {"size", (uint64_t)std::filesystem::file_size(p)},
                                    {"timestamp", (uint64_t)duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count()},
                                    {"scan_mode", "filtered_batch"},
                                    {"batch_limit", batch_size}
                                };
                                try { x4::ipc::log_ipc_message("out", j.dump()); } catch(...) {}
                                scanned++;
                                if (scanned >= batch_size) break;
                            }
                        } catch (...) { continue; }
                    }
                } catch (...) { continue; }
                if (scanned >= batch_size) break;
            }

            nlohmann::json endj = { 
                {"type","scan_summary"}, 
                {"scanned", scanned}, 
                {"filtered_out", filtered_out},
                {"scan_mode", "filtered_batch"},
                {"batch_limit", batch_size}, 
                {"timestamp", (uint64_t)duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count()} 
            };
            x4::ipc::log_ipc_message("out", endj.dump());
            x4::ipc::log_ipc_event("scan", "filtered_batch_scan_finished");
        } catch (const std::exception& e) {
            try { x4::ipc::log_ipc_error(std::string("FilteredBatchScan error: ") + e.what()); } catch(...) {}
        } catch (...) {
            try { x4::ipc::log_ipc_error("FilteredBatchScan unknown error"); } catch(...) {}
        }
        g_filteredBatchScanActive = false;
    }).detach();
}

void TriggerFilteredFullScan() {
    if (g_shutting_down.load()) {
        try { x4::ipc::log_ipc_event("scan", "filtered_full_scan_rejected_shutdown"); } catch(...) {}
        return;
    }
    if (g_filteredFullScanActive.exchange(true)) {
        try { x4::ipc::log_ipc_event("scan", "filtered_full_scan_already_running"); } catch(...) {}
        return;
    }
    std::thread([](){
        try {
            using namespace std::chrono;
            x4::ipc::log_ipc_event("scan", "filtered_full_scan_started");

            // Initialize memory extraction with focused scanning
            x4::memory::initialize_memory_extraction();
            
            // Trigger memory scan first (but with filters)
            x4::memory::trigger_full_scan();

            std::vector<std::filesystem::path> roots;
            char* saveEnv = nullptr;
            size_t saveSize = 0;
            if (_dupenv_s(&saveEnv, &saveSize, "X4_IPC_SAVE_DIR") == 0 && saveEnv != nullptr && saveEnv[0] != '\0') {
                roots.emplace_back(std::string(saveEnv));
                free(saveEnv);
            }
            roots.emplace_back("C:\\Users\\brend\\Documents\\GitHub\\Injector\\temp");
            roots.emplace_back("C:\\Program Files (x86)\\Steam\\steamapps\\common\\X4 Foundations");

            size_t max_files = 100000; // Higher limit for full scan, but still capped
            size_t scanned = 0;
            size_t filtered_out = 0;

            for (auto &r : roots) {
                try {
                    if (!std::filesystem::exists(r)) continue;
                    for (auto it = std::filesystem::recursive_directory_iterator(r); it != std::filesystem::recursive_directory_iterator(); ++it) {
                        try {
                            if (it->is_regular_file()) {
                                auto p = it->path();
                                
                                // Apply filtering
                                if (!is_useful_file(p)) {
                                    filtered_out++;
                                    continue;
                                }
                                
                                nlohmann::json j = {
                                    {"type", "scan"},
                                    {"path", p.string()},
                                    {"size", (uint64_t)std::filesystem::file_size(p)},
                                    {"timestamp", (uint64_t)duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count()},
                                    {"scan_mode", "filtered_full"}
                                };
                                try { x4::ipc::log_ipc_message("out", j.dump()); } catch(...) {}
                                scanned++;
                                if (scanned >= max_files) break;
                            }
                        } catch (...) { continue; }
                    }
                } catch (...) { continue; }
                if (scanned >= max_files) break;
            }

            nlohmann::json endj = { 
                {"type","scan_summary"}, 
                {"scanned", scanned}, 
                {"filtered_out", filtered_out},
                {"scan_mode", "filtered_full"},
                {"max_files", max_files}, 
                {"timestamp", (uint64_t)duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count()} 
            };
            x4::ipc::log_ipc_message("out", endj.dump());
            x4::ipc::log_ipc_event("scan", "filtered_full_scan_finished");
        } catch (const std::exception& e) {
            try { x4::ipc::log_ipc_error(std::string("FilteredFullScan error: ") + e.what()); } catch(...) {}
        } catch (...) {
            try { x4::ipc::log_ipc_error("FilteredFullScan unknown error"); } catch(...) {}
        }
        g_filteredFullScanActive = false;
    }).detach();
}

// Global flag for overnight scanning
static std::atomic<bool> g_overnightScanRunning{false};
static std::unique_ptr<std::thread> g_overnightScanThread;

void TriggerOvernightScan() {
    if (g_shutting_down.load()) {
        try { x4::ipc::log_ipc_event("scan", "overnight_scan_rejected_shutdown"); } catch(...) {}
        return;
    }
    // Stop any existing overnight scan first
    StopOvernightScan();
    
    g_overnightScanRunning = true;
    g_overnightScanThread = std::make_unique<std::thread>([](){
        try {
            using namespace std::chrono;
            x4::ipc::log_ipc_event("scan", "overnight_scan_started");
            
            // Initialize memory extraction
            x4::memory::initialize_memory_extraction();
            
            size_t total_scanned = 0;
            size_t cycle_count = 0;
            size_t filtered_out = 0;
            
            while (g_overnightScanRunning.load()) {
                if (g_shutting_down.load()) {
                    try { x4::ipc::log_ipc_event("scan", "overnight_scan_stopping_shutdown"); } catch(...) {}
                    break;
                }
                try {
                    // Very gentle memory scan every 10 minutes
                    if (cycle_count % 60 == 0) { // Every 60 cycles (10 minutes)
                        if (!g_shutting_down.load()) {
                            x4::memory::trigger_full_scan();
                        }
                    }
                    
                    // Scan just a few files per cycle to minimize impact
                    std::vector<std::filesystem::path> roots;
                    char* saveEnv = nullptr;
                    size_t saveSize = 0;
                    if (_dupenv_s(&saveEnv, &saveSize, "X4_IPC_SAVE_DIR") == 0 && saveEnv != nullptr && saveEnv[0] != '\0') {
                        roots.emplace_back(std::string(saveEnv));
                        free(saveEnv);
                    }
                    roots.emplace_back("C:\\Users\\brend\\Documents\\GitHub\\Injector\\temp");
                    roots.emplace_back("C:\\Program Files (x86)\\Steam\\steamapps\\common\\X4 Foundations");
                    
                    // Only scan 5 files per cycle (very low impact)
                    size_t files_this_cycle = 0;
                    size_t max_files_per_cycle = 5;
                    
                    for (auto &r : roots) {
                        if (!g_overnightScanRunning.load()) break;
                        try {
                            if (!std::filesystem::exists(r)) continue;
                            
                            for (auto it = std::filesystem::recursive_directory_iterator(r); 
                                 it != std::filesystem::recursive_directory_iterator() && g_overnightScanRunning.load(); 
                                 ++it) {
                                try {
                                    if (it->is_regular_file()) {
                                        auto p = it->path();
                                        
                                        // Skip large files to minimize impact
                                        auto file_size = std::filesystem::file_size(p);
                                        if (file_size > 100 * 1024 * 1024) { // Skip files > 100MB
                                            continue;
                                        }

                                        // Apply runtime scan filter / heuristics. If a scan filter is active,
                                        // `is_useful_file` will evaluate it and return true only for matches.
                                        if (!is_useful_file(p)) {
                                            filtered_out++;
                                            continue;
                                        }

                                        nlohmann::json j = {
                                            {"type", "overnight_scan"},
                                            {"path", p.string()},
                                            {"size", (uint64_t)file_size},
                                            {"cycle", cycle_count},
                                            {"timestamp", (uint64_t)duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count()}
                                        };

                                        try {
                                            x4::ipc::log_ipc_message("out", j.dump());
                                        } catch(...) {}

                                        files_this_cycle++;
                                        total_scanned++;
                                        
                                        if (files_this_cycle >= max_files_per_cycle) {
                                            break;
                                        }
                                    }
                                } catch (...) { 
                                    continue; 
                                }
                            }
                        } catch (...) { 
                            continue; 
                        }
                        
                        if (files_this_cycle >= max_files_per_cycle) {
                            break;
                        }
                    }
                    
                    // Log progress every 100 cycles
                    if (cycle_count % 100 == 0) {
                        nlohmann::json progress = {
                            {"type", "overnight_progress"},
                            {"cycle", cycle_count},
                            {"total_scanned", total_scanned},
                            {"filtered_out", filtered_out},
                            {"files_this_cycle", files_this_cycle},
                            {"timestamp", (uint64_t)duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count()}
                        };
                        x4::ipc::log_ipc_message("out", progress.dump());
                    }
                    
                    cycle_count++;
                    
                    // Sleep for 10 seconds between cycles (very low impact)
                    std::this_thread::sleep_for(std::chrono::seconds(10));
                    
                } catch (const std::exception& e) {
                    try { 
                        x4::ipc::log_ipc_error(std::string("OvernightScan cycle error: ") + e.what()); 
                    } catch(...) {}
                    
                    // Sleep longer on error to avoid rapid error loops
                    std::this_thread::sleep_for(std::chrono::seconds(30));
                } catch (...) {
                    try { 
                        x4::ipc::log_ipc_error("OvernightScan unknown cycle error"); 
                    } catch(...) {}
                    
                    std::this_thread::sleep_for(std::chrono::seconds(30));
                }
            }
            
            nlohmann::json endj = {
                {"type", "overnight_scan_summary"},
                {"total_scanned", total_scanned},
                {"filtered_out", filtered_out},
                {"total_cycles", cycle_count},
                {"timestamp", (uint64_t)duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count()}
            };
            x4::ipc::log_ipc_message("out", endj.dump());
            x4::ipc::log_ipc_event("scan", "overnight_scan_stopped");
            
        } catch (const std::exception& e) {
            try { 
                x4::ipc::log_ipc_error(std::string("OvernightScan error: ") + e.what()); 
            } catch(...) {}
        } catch (...) {
            try { 
                x4::ipc::log_ipc_error("OvernightScan unknown error"); 
            } catch(...) {}
        }
    });
}

void StopOvernightScan() {
    if (g_overnightScanRunning.load()) {
        g_overnightScanRunning = false;
        
        if (g_overnightScanThread && g_overnightScanThread->joinable()) {
            g_overnightScanThread->join();
        }
        
        g_overnightScanThread.reset();
        
        try {
            x4::ipc::log_ipc_event("scan", "overnight_scan_stop_requested");
        } catch(...) {}
    }
}
