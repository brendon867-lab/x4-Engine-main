#include "lua_probe_interface.h"
#include "memory/memory_scanner.h"
#include "memory/game_data_extractor.h"
#include "ipc/ipc_file_logger.h"
#include <string>
#include <sstream>
#include <algorithm>
#include <iomanip>
#include <memory>

using namespace x4::memory;

// Global memory scanner instance
static std::unique_ptr<MemoryScanner> g_probe_scanner;
static std::unique_ptr<GameDataExtractor> g_probe_extractor;

// Initialize scanner if needed
static void ensure_scanner_initialized() {
    if (!g_probe_scanner) {
        g_probe_scanner = std::make_unique<MemoryScanner>();
    }
    if (!g_probe_extractor) {
        g_probe_extractor = std::make_unique<GameDataExtractor>(true);
    }
}

// Convert address string to uintptr_t
static uintptr_t parse_address(const char* address_str) {
    if (!address_str) return 0;
    
    std::string addr_str(address_str);
    uintptr_t address = 0;
    
    if (addr_str.find("0x") == 0 || addr_str.find("0X") == 0) {
        // Hex format
        std::stringstream ss;
        ss << std::hex << addr_str.substr(2);
        ss >> address;
    } else {
        // Decimal format
        std::stringstream ss;
        ss << addr_str;
        ss >> address;
    }
    
    return address;
}

extern "C" {

bool read_memory_at_address(const char* address_str, int offset, int maxlen, const char* fmt, ProbeResult* result) {
    if (!result) return false;
    
    // Initialize result
    result->ok = false;
    result->value[0] = '\0';
    result->confidence = 0.0f;
    result->error[0] = '\0';
    
    try {
        ensure_scanner_initialized();
        
        uintptr_t base_address = parse_address(address_str);
        if (base_address == 0) {
            strcpy_s(result->error, sizeof(result->error), "Invalid address format");
            return false;
        }
        
        uintptr_t read_address = base_address + offset;
        
        // Validate address is readable
        if (!is_valid_pointer(read_address)) {
            strcpy_s(result->error, sizeof(result->error), "Address not readable");
            return false;
        }
        
        std::string format(fmt ? fmt : "utf8");
        std::transform(format.begin(), format.end(), format.begin(), ::tolower);
        
        if (format == "utf8" || format == "string") {
            // Read as UTF-8 string
            std::string str = g_probe_scanner->read_string(read_address, maxlen, false);
            if (!str.empty() && is_valid_string_data(str)) {
                strcpy_s(result->value, sizeof(result->value), str.c_str());
                result->ok = true;
                result->confidence = 0.8f;
            } else {
                strcpy_s(result->error, sizeof(result->error), "No valid string found");
            }
        } else if (format == "utf16" || format == "wstring") {
            // Read as UTF-16 string
            std::string str = g_probe_scanner->read_string(read_address, maxlen, true);
            if (!str.empty() && is_valid_string_data(str)) {
                strcpy_s(result->value, sizeof(result->value), str.c_str());
                result->ok = true;
                result->confidence = 0.8f;
            } else {
                strcpy_s(result->error, sizeof(result->error), "No valid wide string found");
            }
        } else if (format == "float") {
            float value;
            if (g_probe_scanner->read_value(read_address, value)) {
                if (std::isfinite(value)) {
                    snprintf(result->value, sizeof(result->value), "%.6f", value);
                    result->ok = true;
                    result->confidence = 0.9f;
                } else {
                    strcpy_s(result->error, sizeof(result->error), "Invalid float value");
                }
            } else {
                strcpy_s(result->error, sizeof(result->error), "Failed to read float");
            }
        } else if (format == "double") {
            double value;
            if (g_probe_scanner->read_value(read_address, value)) {
                if (std::isfinite(value)) {
                    snprintf(result->value, sizeof(result->value), "%.10f", value);
                    result->ok = true;
                    result->confidence = 0.9f;
                } else {
                    strcpy_s(result->error, sizeof(result->error), "Invalid double value");
                }
            } else {
                strcpy_s(result->error, sizeof(result->error), "Failed to read double");
            }
        } else if (format == "int32") {
            int32_t value;
            if (g_probe_scanner->read_value(read_address, value)) {
                snprintf(result->value, sizeof(result->value), "%d", value);
                result->ok = true;
                result->confidence = 0.95f;
            } else {
                strcpy_s(result->error, sizeof(result->error), "Failed to read int32");
            }
        } else if (format == "uint32") {
            uint32_t value;
            if (g_probe_scanner->read_value(read_address, value)) {
                snprintf(result->value, sizeof(result->value), "%u", value);
                result->ok = true;
                result->confidence = 0.95f;
            } else {
                strcpy_s(result->error, sizeof(result->error), "Failed to read uint32");
            }
        } else if (format == "int64") {
            int64_t value;
            if (g_probe_scanner->read_value(read_address, value)) {
                snprintf(result->value, sizeof(result->value), "%lld", value);
                result->ok = true;
                result->confidence = 0.95f;
            } else {
                strcpy_s(result->error, sizeof(result->error), "Failed to read int64");
            }
        } else if (format == "hex") {
            // Read raw bytes and format as hex
            std::vector<uint8_t> buffer(maxlen);
            if (g_probe_scanner->read_memory(read_address, buffer.data(), maxlen)) {
                std::ostringstream hex_stream;
                for (size_t i = 0; i < buffer.size() && i < 64; ++i) {
                    if (i > 0) hex_stream << " ";
                    hex_stream << std::hex << std::setfill('0') << std::setw(2) << (int)buffer[i];
                }
                strcpy_s(result->value, sizeof(result->value), hex_stream.str().c_str());
                result->ok = true;
                result->confidence = 1.0f;
            } else {
                strcpy_s(result->error, sizeof(result->error), "Failed to read memory");
            }
        } else {
            strcpy_s(result->error, sizeof(result->error), "Unknown format");
        }
        
        // Log the probe attempt
        if (x4::ipc::g_ipc_logger) {
            std::ostringstream log_msg;
            log_msg << "Probe: addr=" << address_str << " offset=" << offset 
                   << " fmt=" << format << " ok=" << (result->ok ? "true" : "false");
            if (result->ok) {
                log_msg << " value=" << result->value;
            } else {
                log_msg << " error=" << result->error;
            }
            x4::ipc::log_ipc_event("MemoryProbe", log_msg.str());
        }
        
    } catch (const std::exception& e) {
        snprintf(result->error, sizeof(result->error), "Exception: %s", e.what());
        return false;
    } catch (...) {
        strcpy_s(result->error, sizeof(result->error), "Unknown exception");
        return false;
    }
    
    return result->ok;
}

bool get_ship_coordinates(const char* ship_id, int window_s, ProbeResult* result) {
    if (!result) return false;
    
    // Initialize result
    result->ok = false;
    result->value[0] = '\0';
    result->confidence = 0.0f;
    result->error[0] = '\0';
    
    try {
        ensure_scanner_initialized();
        
        // Extract current game state
        auto game_state = g_probe_extractor->extract_current_state();
        
        std::string target_ship(ship_id ? ship_id : "");
        
        // Look for the ship in extracted data
        for (const auto& ship : game_state.ships) {
            if (target_ship.empty() || ship.name.find(target_ship) != std::string::npos) {
                snprintf(result->value, sizeof(result->value), "%.2f,%.2f,%.2f", 
                        ship.position.x, ship.position.y, ship.position.z);
                result->ok = true;
                result->confidence = 0.85f;
                
                // Log the coordinate extraction
                if (x4::ipc::g_ipc_logger) {
                    std::ostringstream log_msg;
                    log_msg << "Ship coords: " << ship.name << " at " << result->value;
                    x4::ipc::log_ipc_event("ShipCoords", log_msg.str());
                }
                
                return true;
            }
        }
        
        // If no ship found, try player coordinates
        if (target_ship.empty() || target_ship == "player") {
            snprintf(result->value, sizeof(result->value), "%.2f,%.2f,%.2f", 
                    game_state.player.position.x, game_state.player.position.y, game_state.player.position.z);
            result->ok = true;
            result->confidence = 0.9f;
            
            if (x4::ipc::g_ipc_logger) {
                std::ostringstream log_msg;
                log_msg << "Player coords: " << result->value;
                x4::ipc::log_ipc_event("PlayerCoords", log_msg.str());
            }
            
            return true;
        }
        
        strcpy_s(result->error, sizeof(result->error), "Ship not found");
        
    } catch (const std::exception& e) {
        snprintf(result->error, sizeof(result->error), "Exception: %s", e.what());
    } catch (...) {
        strcpy_s(result->error, sizeof(result->error), "Unknown exception");
    }
    
    return false;
}

int dump_enum_table(const char* table_name, EnumEntry* entries, int max_entries) {
    if (!table_name || !entries || max_entries <= 0) return 0;
    
    int count = 0;
    std::string table(table_name);
    
    try {
        if (table == "faction") {
            // Hardcoded faction data for now - could be extracted from memory
            const char* faction_data[][2] = {
                {"argon", "Argon Federation"},
                {"teladi", "Teladi Company"},
                {"paranid", "Paranid Holy Order"},
                {"split", "Split Vendetta"},
                {"xenon", "Xenon"},
                {"khaak", "Kha'ak"},
                {"pirates", "Pirates"},
                {"player", "Player"},
                {nullptr, nullptr}
            };
            
            for (int i = 0; faction_data[i][0] && count < max_entries; ++i) {
                strcpy_s(entries[count].key, sizeof(entries[count].key), faction_data[i][0]);
                strcpy_s(entries[count].name, sizeof(entries[count].name), faction_data[i][1]);
                count++;
            }
        } else if (table == "ware") {
            // Hardcoded ware data - could be extracted from memory
            const char* ware_data[][2] = {
                {"energycells", "Energy Cells"},
                {"foodrations", "Food Rations"},
                {"water", "Water"},
                {"medicalsupp", "Medical Supplies"},
                {"spices", "Spices"},
                {"spaceweed", "Space Weed"},
                {"nostalgia", "Nostrop Oil"},
                {"silicon", "Silicon Wafers"},
                {"ore", "Ore"},
                {"refinedmetal", "Refined Metals"},
                {nullptr, nullptr}
            };
            
            for (int i = 0; ware_data[i][0] && count < max_entries; ++i) {
                strcpy_s(entries[count].key, sizeof(entries[count].key), ware_data[i][0]);
                strcpy_s(entries[count].name, sizeof(entries[count].name), ware_data[i][1]);
                count++;
            }
        } else if (table == "sector") {
            // Hardcoded sector data - could be extracted from memory
            const char* sector_data[][2] = {
                {"cluster_01_sector001", "Argon Prime"},
                {"cluster_02_sector001", "Second Contact II"},
                {"cluster_03_sector001", "Paranid Home"},
                {"cluster_04_sector001", "Split Home"},
                {"cluster_05_sector001", "Teladi Home"},
                {"cluster_06_sector001", "Xenon Sector"},
                {nullptr, nullptr}
            };
            
            for (int i = 0; sector_data[i][0] && count < max_entries; ++i) {
                strcpy_s(entries[count].key, sizeof(entries[count].key), sector_data[i][0]);
                strcpy_s(entries[count].name, sizeof(entries[count].name), sector_data[i][1]);
                count++;
            }
        }
        
        // Log the enum dump
        if (x4::ipc::g_ipc_logger && count > 0) {
            std::ostringstream log_msg;
            log_msg << "Enum dump: " << table_name << " returned " << count << " entries";
            x4::ipc::log_ipc_event("EnumDump", log_msg.str());
        }
        
    } catch (...) {
        // Return whatever we managed to collect
    }
    
    return count;
}

bool trigger_memory_scan() {
    try {
        ensure_scanner_initialized();
        
        // Trigger a memory scan using the existing infrastructure
        x4::memory::trigger_full_scan();
        
        if (x4::ipc::g_ipc_logger) {
            x4::ipc::log_ipc_event("MemoryProbe", "Full memory scan triggered from Lua");
        }
        
        return true;
    } catch (...) {
        return false;
    }
}

bool extract_game_state(ShipData* ships, int max_ships, int* ship_count) {
    if (!ships || !ship_count || max_ships <= 0) return false;
    
    *ship_count = 0;
    
    try {
        ensure_scanner_initialized();
        
        auto game_state = g_probe_extractor->extract_current_state();
        
        for (const auto& ship : game_state.ships) {
            if (*ship_count >= max_ships) break;
            
            auto& ship_data = ships[*ship_count];
            strcpy_s(ship_data.name, sizeof(ship_data.name), ship.name.c_str());
            ship_data.position.x = ship.position.x;
            ship_data.position.y = ship.position.y;
            ship_data.position.z = ship.position.z;
            ship_data.health = ship.health;
            ship_data.shield = ship.shield;
            strcpy_s(ship_data.owner, sizeof(ship_data.owner), ship.owner.c_str());
            
            (*ship_count)++;
        }
        
        if (x4::ipc::g_ipc_logger && *ship_count > 0) {
            std::ostringstream log_msg;
            log_msg << "Game state extracted: " << *ship_count << " ships";
            x4::ipc::log_ipc_event("GameState", log_msg.str());
        }
        
        return true;
    } catch (...) {
        return false;
    }
}

} // extern "C"