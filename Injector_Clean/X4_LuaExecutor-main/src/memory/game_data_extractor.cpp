#include "game_data_extractor.h"
#include <chrono>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <string>
#include <cmath>
#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>

namespace x4::memory {

GameDataExtractor::GameDataExtractor(bool enable_logging) 
    : logging_enabled_(enable_logging), 
      ship_scan_enabled_(true),
      station_scan_enabled_(true),
      continuous_active_(false) {
    scanner_ = std::make_unique<MemoryScanner>();
}

GameDataExtractor::~GameDataExtractor() {
    stop_continuous_extraction();
}

GameDataExtractor::GameState GameDataExtractor::extract_current_state() {
    GameState state;
    state.scan_timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    
    // Extract player data
    extract_player_data(state.player);
    
    // Extract ships if enabled
    if (ship_scan_enabled_) {
        state.ships = extract_ships();
    }
    
    // Extract stations if enabled
    if (station_scan_enabled_) {
        state.stations = extract_stations();
    }
    
    return state;
}

bool GameDataExtractor::extract_player_data(GameState::Player& player) {
    auto player_results = scanner_->scan_player_data();
    
    for (const auto& result : player_results) {
        if (parse_player_data(result, player)) {
            if (on_player_update_) {
                on_player_update_(player);
            }
            
            // Notify EngineCore - TEMPORARILY DISABLED TO PREVENT CRASHES
            /*
            try {
                Engine::GetEngine().OnPlayerUpdate(
                    0, // Player ID (we'll use 0 for now)
                    player.credits,
                    player.current_ship,
                    "Unknown" // Sector - not available yet
                );
            } catch (...) {
                // Engine not initialized or error - continue silently
            }
            */
            
            return true;
        }
    }
    
    return false;
}

std::vector<GameDataExtractor::GameState::Ship> GameDataExtractor::extract_ships() {
    std::vector<GameState::Ship> ships;
    auto ship_results = scanner_->scan_ships();
    
    for (const auto& result : ship_results) {
        GameState::Ship ship;
        if (parse_ship_data(result, ship)) {
            ships.push_back(ship);
            
            if (on_ship_detected_) {
                on_ship_detected_(ship);
            }
            
            // Test: Re-enable ONLY OnEntityDetected with enhanced validation
            try {
                // Validate ship data before sending to EngineCore
                if (!ship.name.empty() && 
                    ship.name.length() > 2 && 
                    ship.name.length() < 128 &&
                    x4::memory::is_valid_string_data(ship.name) &&
                    std::isfinite(ship.position.x) && 
                    std::isfinite(ship.position.y) && 
                    std::isfinite(ship.position.z)) {
                    
                    // Generate a simple hash-based ID from position and name
                    uint64_t shipId = std::hash<std::string>{}(ship.name + std::to_string(ship.position.x));
                    
                    // Only call OnEntityDetected for now - minimal risk
                    Engine::GetEngine().OnEntityDetected(
                        shipId,
                        ship.name,
                        "ship",
                        ship.position.x,
                        ship.position.y,
                        ship.position.z
                    );
                    
                    // Enhanced analysis still disabled - requires stable OnShipUpdate first
                    /*
                    // Enhanced analysis using extracted data
                    if (Engine::GetEngine().IsInValidRegion(shipId)) {
                        float lifetime = Engine::GetEngine().GetRootLifetime(shipId);
                        auto triplets = Engine::GetEngine().GetTripletsForRoot(shipId);
                        
                        if (lifetime > 1.0f) {
                            std::ostringstream oss;
                            oss << "Ship " << ship.name << " at valid region with lifetime " 
                                << lifetime << "s, triplets: " << triplets.size();
                            x4::ipc::log_ipc_event("EngineCore", oss.str());
                        }
                    }
                    */
                }
            } catch (...) {
                // Engine not initialized or error - continue silently
            }
        }
    }
    
    return ships;
}

std::vector<x4::memory::GameDataExtractor::GameState::Station> x4::memory::GameDataExtractor::extract_stations() {
    std::vector<GameState::Station> stations;
    auto station_results = scanner_->scan_stations();
    
    for (const auto& result : station_results) {
        GameState::Station station;
        if (parse_station_data(result, station)) {
            stations.push_back(station);
            
            // Test: Re-enable ONLY OnEntityDetected for stations with validation
            try {
                // Validate station data before sending to EngineCore
                if (!station.name.empty() && 
                    station.name.length() > 2 && 
                    station.name.length() < 128 &&
                    x4::memory::is_valid_string_data(station.name) &&
                    std::isfinite(station.position.x) && 
                    std::isfinite(station.position.y) && 
                    std::isfinite(station.position.z)) {
                    
                    // Generate a simple hash-based ID from position and name
                    uint64_t stationId = std::hash<std::string>{}(station.name + std::to_string(station.position.x));
                    
                    // Only call OnEntityDetected for now - minimal risk
                    Engine::GetEngine().OnEntityDetected(
                        stationId,
                        station.name,
                        "station",
                        station.position.x,
                        station.position.y,
                        station.position.z
                    );
                    
                    // OnStationUpdate still disabled - requires stable basic callbacks first
                    /*
                    Engine::GetEngine().OnStationUpdate(
                        stationId,
                        station.owner,
                        station.type
                    );
                    */
                }
            } catch (...) {
                // Engine not initialized or error - continue silently
            }
        }
    }
    
    return stations;
}

bool GameDataExtractor::parse_ship_data(const MemoryScanner::ScanResult& result, GameState::Ship& ship) {
    try {
        if (result.description == "Ship_Name" && result.data.size() >= 1) {
            // Try to read as null-terminated string, but validate thoroughly
            std::string name;
            for (size_t i = 0; i < result.data.size() && result.data[i] != 0; ++i) {
                char c = static_cast<char>(result.data[i]);
                if (c >= 32 && c <= 126) {  // Printable ASCII only
                    name += c;
                } else {
                    break;  // Stop at first non-printable character
                }
            }
            
            // Use the new string validation function
            if (!name.empty() && name.length() > 2 && x4::memory::is_valid_string_data(name)) {
                ship.name = name;
                return true;
            }
        } else if (result.description == "Ship_Position" && result.data.size() >= 12) {
            // Read 3 floats for x, y, z
            const float* pos = reinterpret_cast<const float*>(result.data.data());
            
            // Validate float values are reasonable
            if (std::isfinite(pos[0]) && std::isfinite(pos[1]) && std::isfinite(pos[2]) &&
                abs(pos[0]) < 1e6f && abs(pos[1]) < 1e6f && abs(pos[2]) < 1e6f) {
                ship.position.x = pos[0];
                ship.position.y = pos[1];
                ship.position.z = pos[2];
                return true;
            }
        } else if (result.description == "Ship_Health" && result.data.size() >= 4) {
            const float* health = reinterpret_cast<const float*>(result.data.data());
            if (std::isfinite(*health) && *health >= 0.0f && *health <= 10000.0f) {
                ship.health = *health;
                return true;
            }
        } else if (result.description == "Ship_Shield" && result.data.size() >= 4) {
            const float* shield = reinterpret_cast<const float*>(result.data.data());
            if (std::isfinite(*shield) && *shield >= 0.0f && *shield <= 10000.0f) {
                ship.shield = *shield;
                return true;
            }
        }
    } catch (...) {
        return false;
    }
    
    return false;
}

bool GameDataExtractor::parse_station_data(const MemoryScanner::ScanResult& result, GameState::Station& station) {
    try {
        if (result.description == "Station_Name" && result.data.size() >= 1) {
            // Safely extract printable ASCII characters only
            std::string name;
            for (size_t i = 0; i < result.data.size() && result.data[i] != 0; ++i) {
                char c = static_cast<char>(result.data[i]);
                if (c >= 32 && c <= 126) {  // Printable ASCII only
                    name += c;
                } else {
                    break;  // Stop at first non-printable character
                }
            }
            
            // Use the new string validation function
            if (!name.empty() && name.length() > 2 && x4::memory::is_valid_string_data(name)) {
                station.name = name;
                return true;
            }
        } else if (result.description == "Station_Position" && result.data.size() >= 12) {
            const float* pos = reinterpret_cast<const float*>(result.data.data());
            
            // Validate float values are reasonable
            if (std::isfinite(pos[0]) && std::isfinite(pos[1]) && std::isfinite(pos[2]) &&
                abs(pos[0]) < 1e6f && abs(pos[1]) < 1e6f && abs(pos[2]) < 1e6f) {
                station.position.x = pos[0];
                station.position.y = pos[1];
                station.position.z = pos[2];
                return true;
            }
        }
    } catch (...) {
        return false;
    }
    
    return false;
}

bool GameDataExtractor::parse_player_data(const MemoryScanner::ScanResult& result, GameState::Player& player) {
    try {
        if (result.description == "Player_Credits" && result.data.size() >= 8) {
            const double* credits = reinterpret_cast<const double*>(result.data.data());
            player.credits = *credits;
            return true;
        } else if (result.description == "Player_Position" && result.data.size() >= 12) {
            const float* pos = reinterpret_cast<const float*>(result.data.data());
            player.position.x = pos[0];
            player.position.y = pos[1];
            player.position.z = pos[2];
            return true;
        }
    } catch (...) {
        return false;
    }
    
    return false;
}

nlohmann::json GameDataExtractor::export_as_json(const GameState& state) {
    nlohmann::json j;
    
    j["timestamp"] = state.scan_timestamp;
    j["player"]["name"] = state.player.name;
    j["player"]["credits"] = state.player.credits;
    j["player"]["position"]["x"] = state.player.position.x;
    j["player"]["position"]["y"] = state.player.position.y;
    j["player"]["position"]["z"] = state.player.position.z;
    j["player"]["current_ship"] = state.player.current_ship;
    
    j["ships"] = nlohmann::json::array();
    for (const auto& ship : state.ships) {
        nlohmann::json ship_json;
        ship_json["name"] = ship.name;
        ship_json["type"] = ship.type;
        ship_json["position"]["x"] = ship.position.x;
        ship_json["position"]["y"] = ship.position.y;
        ship_json["position"]["z"] = ship.position.z;
        ship_json["health"] = ship.health;
        ship_json["shield"] = ship.shield;
        ship_json["owner"] = ship.owner;
        j["ships"].push_back(ship_json);
    }
    
    j["stations"] = nlohmann::json::array();
    for (const auto& station : state.stations) {
        nlohmann::json station_json;
        station_json["name"] = station.name;
        station_json["type"] = station.type;
        station_json["position"]["x"] = station.position.x;
        station_json["position"]["y"] = station.position.y;
        station_json["position"]["z"] = station.position.z;
        station_json["owner"] = station.owner;
        station_json["sector"] = station.sector;
        j["stations"].push_back(station_json);
    }
    
    return j;
}

void GameDataExtractor::log_game_state(const GameState& state) {
    if (!logging_enabled_) return;
    
    try {
        nlohmann::json j = export_as_json(state);
        
        if (x4::ipc::g_ipc_logger && x4::ipc::g_ipc_logger->is_enabled()) {
            x4::ipc::log_ipc_message("MemoryExtract", j.dump());
            
            // Log summary
            std::ostringstream summary;
            summary << "Memory scan: " << state.ships.size() << " ships, " 
                   << state.stations.size() << " stations, player credits: " 
                   << state.player.credits;
            x4::ipc::log_ipc_event("MemoryScan", summary.str());
        }
    } catch (const std::exception& e) {
        if (x4::ipc::g_ipc_logger) {
            x4::ipc::log_ipc_error(std::string("Memory extraction error: ") + e.what());
        }
    }
}

void GameDataExtractor::start_continuous_extraction(int interval_ms) {
    if (continuous_active_) {
        stop_continuous_extraction();
    }
    
    continuous_active_ = true;
    continuous_thread_ = std::thread([this, interval_ms]() {
        continuous_extraction_loop();
    });
    
    if (logging_enabled_) {
        x4::ipc::log_ipc_event("MemoryExtractor", "Continuous extraction started");
    }
}

void GameDataExtractor::stop_continuous_extraction() {
    if (continuous_active_) {
        continuous_active_ = false;
        if (continuous_thread_.joinable()) {
            continuous_thread_.join();
        }
        
        if (logging_enabled_) {
            x4::ipc::log_ipc_event("MemoryExtractor", "Continuous extraction stopped");
        }
    }
}

void GameDataExtractor::continuous_extraction_loop() {
    while (continuous_active_) {
        try {
            GameState state = extract_current_state();
            log_game_state(state);
            
            std::this_thread::sleep_for(std::chrono::milliseconds(5000));
        } catch (const std::exception& e) {
            if (logging_enabled_) {
                x4::ipc::log_ipc_error(std::string("Continuous extraction error: ") + e.what());
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1000));
        }
    }
}

// Global utility functions
static std::unique_ptr<GameDataExtractor> g_extractor;

void initialize_memory_extraction() {
    if (!g_extractor) {
        g_extractor = std::make_unique<GameDataExtractor>(true);
        
        // Set up callbacks for real-time notifications
        g_extractor->set_on_ship_detected([](const GameDataExtractor::GameState::Ship& ship) {
            if (x4::ipc::g_ipc_logger) {
                nlohmann::json ship_json;
                ship_json["type"] = "ship_detected";
                ship_json["name"] = ship.name;
                ship_json["position"]["x"] = ship.position.x;
                ship_json["position"]["y"] = ship.position.y;
                ship_json["position"]["z"] = ship.position.z;
                ship_json["health"] = ship.health;
                ship_json["shield"] = ship.shield;
                x4::ipc::log_ipc_message("MemoryEvent", ship_json.dump());
            }
        });
        
        g_extractor->set_on_player_update([](const GameDataExtractor::GameState::Player& player) {
            if (x4::ipc::g_ipc_logger) {
                nlohmann::json player_json;
                player_json["type"] = "player_update";
                player_json["credits"] = player.credits;
                player_json["position"]["x"] = player.position.x;
                player_json["position"]["y"] = player.position.y;
                player_json["position"]["z"] = player.position.z;
                x4::ipc::log_ipc_message("MemoryEvent", player_json.dump());
            }
        });
        
        x4::ipc::log_ipc_event("MemoryExtractor", "Memory extraction system initialized");
    }
}

void trigger_full_scan() {
    if (!g_extractor) {
        initialize_memory_extraction();
    }
    
    if (g_extractor) {
        try {
            // First do the targeted scan
            auto state = g_extractor->extract_current_state();
            g_extractor->log_game_state(state);
            
            x4::ipc::log_ipc_event("MemoryExtractor", "Full scan triggered - starting comprehensive memory scan...");
            
            // Then do the comprehensive memory scan like Cheat Engine
            scan_all_memory_regions();
            
        } catch (const std::exception& e) {
            x4::ipc::log_ipc_error(std::string("Full scan error: ") + e.what());
        }
    }
}

void log_memory_scan_results(const std::vector<MemoryScanner::ScanResult>& results) {
    if (x4::ipc::g_ipc_logger && x4::ipc::g_ipc_logger->is_enabled()) {
        for (const auto& result : results) {
            nlohmann::json j;
            j["type"] = "memory_scan_result";
            j["description"] = result.description;
            j["address"] = format_address(result.address);
            j["size"] = result.size;
            // Safe hex encoding - short preview
            std::ostringstream hex_stream;
            size_t hex_limit = (result.data.size() < 64) ? result.data.size() : 64;
            for (size_t i = 0; i < hex_limit; ++i) {
                if (i > 0) hex_stream << " ";
                hex_stream << std::hex << std::setfill('0') << std::setw(2) << (int)result.data[i];
            }
            j["hex_bytes"] = hex_stream.str();

            // Safe ASCII preview (printable ASCII range)
            std::string ascii_preview;
            size_t ascii_limit = (result.data.size() < 32) ? result.data.size() : 32;
            for (size_t i = 0; i < ascii_limit; ++i) {
                unsigned char uc = result.data[i];
                ascii_preview += (uc >= 32 && uc <= 126) ? static_cast<char>(uc) : '.';
            }
            j["ascii_preview"] = ascii_preview;

            // Try to detect UTF-16LE (common on Windows games) and provide a UTF-8 preview
            std::string utf16_preview;
            if (result.data.size() >= 4 && (result.data.size() % 2 == 0)) {
                std::wstring wstr;
                for (size_t i = 0; i + 1 < result.data.size(); i += 2) {
                    wchar_t wc = static_cast<wchar_t>(result.data[i] | (result.data[i+1] << 8));
                    if (wc == 0) break;
                    // Accept common printable BMP characters and some punctuation
                    if ((wc >= 0x20 && wc <= 0x7E) || (wc >= 0xA0 && wc <= 0xFFEF)) {
                        wstr.push_back(wc);
                        if (wstr.size() > 64) break;
                    } else {
                        // if we encounter many non-printable wide chars, bail out
                        if (wstr.empty()) { wstr.clear(); break; }
                        break;
                    }
                }
                if (!wstr.empty()) {
                    try {
                        // Use Windows API instead of deprecated std::wstring_convert
                        int needed = WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), -1, nullptr, 0, nullptr, nullptr);
                        if (needed > 1) {
                            std::vector<char> buffer(needed);
                            if (WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), -1, buffer.data(), needed, nullptr, nullptr) > 0) {
                                utf16_preview = std::string(buffer.data());
                            }
                        }
                    } catch (...) {
                        utf16_preview.clear();
                    }
                }
            }
            if (!utf16_preview.empty()) j["utf16_preview"] = utf16_preview;

            // Base64 encode the first N bytes of raw data so the JSON is always valid UTF-8
            auto base64_encode = [](const std::vector<uint8_t>& in) {
                static const char* table = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
                std::string out;
                size_t i = 0;
                while (i + 2 < in.size()) {
                    uint32_t triple = (in[i] << 16) | (in[i+1] << 8) | in[i+2];
                    out.push_back(table[(triple >> 18) & 0x3F]);
                    out.push_back(table[(triple >> 12) & 0x3F]);
                    out.push_back(table[(triple >> 6) & 0x3F]);
                    out.push_back(table[triple & 0x3F]);
                    i += 3;
                }
                if (i < in.size()) {
                    uint32_t triple = 0;
                    int rem = 0;
                    triple |= in[i] << 16; rem++;
                    if (i + 1 < in.size()) { triple |= in[i+1] << 8; rem++; }
                    out.push_back(table[(triple >> 18) & 0x3F]);
                    out.push_back(table[(triple >> 12) & 0x3F]);
                    out.push_back(rem > 1 ? table[(triple >> 6) & 0x3F] : '=');
                    out.push_back('=');
                }
                return out;
            };

            size_t b64_limit = (result.data.size() < 128) ? result.data.size() : 128;
            std::vector<uint8_t> raw_prefix(result.data.begin(), result.data.begin() + b64_limit);
            j["raw_base64"] = base64_encode(raw_prefix);

            // Full short hex string (safe) for debugging
            std::ostringstream full_hex;
            for (size_t i = 0; i < hex_limit; ++i) {
                full_hex << std::hex << std::setfill('0') << std::setw(2) << (int)result.data[i];
                if (i + 1 < hex_limit) full_hex << " ";
            }
            j["full_hex_preview"] = full_hex.str();

            x4::ipc::log_ipc_message("MemoryScan", j.dump());
        }
    }
}

// Comprehensive memory scanner like Cheat Engine
void scan_all_memory_regions() {
    if (!x4::ipc::g_ipc_logger || !x4::ipc::g_ipc_logger->is_enabled()) return;
    
    HANDLE process = GetCurrentProcess();
    SYSTEM_INFO sysInfo;
    GetSystemInfo(&sysInfo);
    
    uintptr_t address = (uintptr_t)sysInfo.lpMinimumApplicationAddress;
    uintptr_t maxAddress = (uintptr_t)sysInfo.lpMaximumApplicationAddress;
    
    x4::ipc::log_ipc_event("MemoryScanner", "Starting comprehensive memory scan...");
    
    int regionCount = 0;
    int scannedRegions = 0;
    size_t totalBytes = 0;
    
    while (address < maxAddress) {
        MEMORY_BASIC_INFORMATION mbi;
        if (VirtualQuery((void*)address, &mbi, sizeof(mbi)) == 0) break;
        
        regionCount++;
        
        // Skip uncommitted, guard, or inaccessible pages
        bool canRead = (mbi.State == MEM_COMMIT) && 
                      (mbi.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE)) &&
                      !(mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS));
        
        if (canRead && mbi.RegionSize > 0) {
            try {
                // Read the memory region
                std::vector<uint8_t> buffer(mbi.RegionSize);
                SIZE_T bytesRead = 0;
                
                if (ReadProcessMemory(process, mbi.BaseAddress, buffer.data(), mbi.RegionSize, &bytesRead) && bytesRead > 0) {
                    scannedRegions++;
                    totalBytes += bytesRead;
                    
                    // Log region info
                    nlohmann::json regionInfo;
                    regionInfo["type"] = "memory_region";
                    regionInfo["base_address"] = format_address((uintptr_t)mbi.BaseAddress);
                    regionInfo["size"] = mbi.RegionSize;
                    regionInfo["bytes_read"] = bytesRead;
                    regionInfo["protect"] = mbi.Protect;
                    regionInfo["state"] = mbi.State;
                    regionInfo["region_type"] = mbi.Type;
                    
                    // Determine memory type
                    std::string memType = "Unknown";
                    if (mbi.Type == MEM_IMAGE) memType = "Image";
                    else if (mbi.Type == MEM_MAPPED) memType = "Mapped";
                    else if (mbi.Type == MEM_PRIVATE) memType = "Private";
                    regionInfo["memory_type"] = memType;
                    
                    // Get module info if it's an image
                    if (mbi.Type == MEM_IMAGE) {
                        char moduleName[MAX_PATH];
                        if (GetModuleFileNameA((HMODULE)mbi.AllocationBase, moduleName, MAX_PATH)) {
                            regionInfo["module"] = std::string(moduleName);
                        }
                    }
                    
                    x4::ipc::log_ipc_message("MemoryRegion", regionInfo.dump());
                    
                    // Scan for interesting data patterns in this region
                    scan_region_for_patterns(buffer, (uintptr_t)mbi.BaseAddress, bytesRead);
                }
            } catch (...) {
                // Continue on any errors
            }
        }
        
        address = (uintptr_t)mbi.BaseAddress + mbi.RegionSize;
        
        // Prevent infinite scanning
        if (scannedRegions > 1000) break;
    }
    
    std::ostringstream summary;
    summary << "Memory scan complete: " << scannedRegions << "/" << regionCount 
           << " regions scanned, " << (totalBytes / 1024 / 1024) << " MB analyzed";
    x4::ipc::log_ipc_event("MemoryScanner", summary.str());
}

void scan_region_for_patterns(const std::vector<uint8_t>& data, uintptr_t baseAddress, size_t size) {
    // Look for interesting patterns: strings, floats, pointers, etc.
    
    // 1. Scan for ASCII strings (4+ printable chars)
    for (size_t i = 0; i < size - 4; ++i) {
        if (data[i] >= 32 && data[i] <= 126) {
            size_t strLen = 0;
            while (i + strLen < size && data[i + strLen] >= 32 && data[i + strLen] <= 126 && strLen < 256) {
                strLen++;
            }
            
            if (strLen >= 4) {
                std::string str(reinterpret_cast<const char*>(&data[i]), strLen);
                
                nlohmann::json stringData;
                stringData["type"] = "ascii_string";
                stringData["address"] = format_address(baseAddress + i);
                stringData["length"] = strLen;
                stringData["value"] = str;
                
                x4::ipc::log_ipc_message("MemoryData", stringData.dump());
                
                i += strLen - 1; // Skip ahead
            }
        }
    }
    
    // 2. Scan for UTF-16LE strings
    for (size_t i = 0; i < size - 8; i += 2) {
        if (data[i] >= 32 && data[i] <= 126 && data[i + 1] == 0) {
            size_t strLen = 0;
            while (i + strLen * 2 + 1 < size && 
                   data[i + strLen * 2] >= 32 && data[i + strLen * 2] <= 126 &&
                   data[i + strLen * 2 + 1] == 0 && strLen < 128) {
                strLen++;
            }
            
            if (strLen >= 4) {
                std::wstring wstr;
                for (size_t j = 0; j < strLen; ++j) {
                    wstr.push_back(static_cast<wchar_t>(data[i + j * 2]));
                }
                
                // Convert to UTF-8
                int needed = WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), -1, nullptr, 0, nullptr, nullptr);
                if (needed > 1) {
                    std::vector<char> buffer(needed);
                    if (WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), -1, buffer.data(), needed, nullptr, nullptr) > 0) {
                        nlohmann::json stringData;
                        stringData["type"] = "utf16_string";
                        stringData["address"] = format_address(baseAddress + i);
                        stringData["length"] = strLen;
                        stringData["value"] = std::string(buffer.data());
                        
                        x4::ipc::log_ipc_message("MemoryData", stringData.dump());
                    }
                }
                
                i += strLen * 2 - 2; // Skip ahead
            }
        }
    }
    
    // 3. Scan for float values (game coordinates, health, etc.)
    for (size_t i = 0; i < size - 4; i += 4) {
        float f = *reinterpret_cast<const float*>(&data[i]);
        
        // Look for reasonable game values
        if (std::isfinite(f) && f > -1e6 && f < 1e6 && f != 0.0f) {
            nlohmann::json floatData;
            floatData["type"] = "float_value";
            floatData["address"] = format_address(baseAddress + i);
            floatData["value"] = f;
            
            x4::ipc::log_ipc_message("MemoryData", floatData.dump());
        }
    }
    
    // 4. Scan for double values
    for (size_t i = 0; i < size - 8; i += 8) {
        double d = *reinterpret_cast<const double*>(&data[i]);
        
        // Look for reasonable game values (credits, large numbers)
        if (std::isfinite(d) && d > -1e12 && d < 1e12 && d != 0.0) {
            nlohmann::json doubleData;
            doubleData["type"] = "double_value";
            doubleData["address"] = format_address(baseAddress + i);
            doubleData["value"] = d;
            
            x4::ipc::log_ipc_message("MemoryData", doubleData.dump());
        }
    }
    
    // 5. Scan for 32-bit integers
    for (size_t i = 0; i < size - 4; i += 4) {
        uint32_t val = *reinterpret_cast<const uint32_t*>(&data[i]);
        
        // Look for interesting ranges (IDs, counts, etc.)
        if (val > 0 && val < 1000000) {
            nlohmann::json intData;
            intData["type"] = "uint32_value";
            intData["address"] = format_address(baseAddress + i);
            intData["value"] = val;
            
            x4::ipc::log_ipc_message("MemoryData", intData.dump());
        }
    }
    
    // 6. Scan for pointers (valid memory addresses)
    for (size_t i = 0; i < size - 8; i += 8) {
        uintptr_t ptr = *reinterpret_cast<const uintptr_t*>(&data[i]);
        
        // Check if it looks like a valid pointer
        if (ptr > 0x400000 && ptr < 0x7FFFFFFFFFFF) {
            MEMORY_BASIC_INFORMATION mbi;
            if (VirtualQuery((void*)ptr, &mbi, sizeof(mbi)) != 0 && mbi.State == MEM_COMMIT) {
                nlohmann::json ptrData;
                ptrData["type"] = "pointer_value";
                ptrData["address"] = format_address(baseAddress + i);
                ptrData["points_to"] = format_address(ptr);
                
                x4::ipc::log_ipc_message("MemoryData", ptrData.dump());
            }
        }
    }
}

} // namespace x4::memory