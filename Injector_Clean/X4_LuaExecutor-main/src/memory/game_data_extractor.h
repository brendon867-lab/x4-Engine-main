#pragma once

#include "memory_scanner.h"
#include "../ipc/ipc_file_logger.h"
#include "../engine/EngineCore.h"
#include <nlohmann/json.hpp>

namespace x4::memory {

/**
 * High-level interface for extracting and logging game data
 * Integrates memory scanning with IPC logging system
 */
class GameDataExtractor {
public:
    struct GameState {
        struct Position { float x, y, z; };
        
        struct Player {
            std::string name;
            double credits;
            Position position;
            std::string current_ship;
        } player;
        
        struct Ship {
            std::string name;
            std::string type;
            Position position;
            float health;
            float shield;
            std::string owner;
        };
        
        struct Station {
            std::string name;
            std::string type;
            Position position;
            std::string owner;
            std::string sector;
        };
        
        std::vector<Ship> ships;
        std::vector<Station> stations;
        uint64_t scan_timestamp;
    };

    explicit GameDataExtractor(bool enable_logging = true);
    ~GameDataExtractor();

    // Main extraction functions
    GameState extract_current_state();
    bool extract_player_data(GameState::Player& player);
    std::vector<GameState::Ship> extract_ships();
    std::vector<GameState::Station> extract_stations();
    
    // Continuous monitoring
    void start_continuous_extraction(int interval_ms = 5000);
    void stop_continuous_extraction();
    
    // Data export
    nlohmann::json export_as_json(const GameState& state);
    void log_game_state(const GameState& state);
    
    // Configuration
    void set_ship_scan_enabled(bool enabled) { ship_scan_enabled_ = enabled; }
    void set_station_scan_enabled(bool enabled) { station_scan_enabled_ = enabled; }
    void set_logging_enabled(bool enabled) { logging_enabled_ = enabled; }
    
    // Event callbacks
    void set_on_ship_detected(std::function<void(const GameState::Ship&)> callback) { 
        on_ship_detected_ = callback; 
    }
    void set_on_player_update(std::function<void(const GameState::Player&)> callback) { 
        on_player_update_ = callback; 
    }

private:
    std::unique_ptr<MemoryScanner> scanner_;
    bool logging_enabled_;
    bool ship_scan_enabled_;
    bool station_scan_enabled_;
    bool continuous_active_;
    std::thread continuous_thread_;
    
    // Callbacks
    std::function<void(const GameState::Ship&)> on_ship_detected_;
    std::function<void(const GameState::Player&)> on_player_update_;
    
    // Internal helpers
    bool parse_ship_data(const MemoryScanner::ScanResult& result, GameState::Ship& ship);
    bool parse_station_data(const MemoryScanner::ScanResult& result, GameState::Station& station);
    bool parse_player_data(const MemoryScanner::ScanResult& result, GameState::Player& player);
    
    void continuous_extraction_loop();
};

// Utility functions for integration with existing systems
void initialize_memory_extraction();
void trigger_full_scan();
void log_memory_scan_results(const std::vector<MemoryScanner::ScanResult>& results);

// Comprehensive memory scanning like Cheat Engine
void scan_all_memory_regions();
void scan_region_for_patterns(const std::vector<uint8_t>& data, uintptr_t baseAddress, size_t size);

} // namespace x4::memory