#pragma once

#include <Windows.h>
#include <vector>
#include <string>
#include <memory>
#include <functional>
#include <thread>

namespace x4::memory {

/**
 * Memory scanning utilities for extracting game data structures
 * Similar to Cheat Engine functionality but integrated into our injector
 */
class MemoryScanner {
public:
    struct ScanResult {
        uintptr_t address;
        size_t size;
        std::vector<uint8_t> data;
        std::string description;
    };

    struct MemoryPattern {
        std::string name;
        std::string pattern;  // IDA-style pattern: "48 8B 0D ? ? ? ? 48 85 C9"
        std::string mask;     // "xxx????xxx" or empty to auto-generate
        ptrdiff_t offset;     // Offset from found pattern to actual data
        size_t data_size;     // Size of data to read
    };

    explicit MemoryScanner(HANDLE process = GetCurrentProcess());
    ~MemoryScanner();

    // Pattern scanning
    std::vector<uintptr_t> scan_pattern(const std::string& pattern, const std::string& mask = "");
    std::vector<uintptr_t> scan_pattern_in_module(const std::string& module_name, const std::string& pattern, const std::string& mask = "");
    
    // Memory reading
    bool read_memory(uintptr_t address, void* buffer, size_t size);
    template<typename T>
    bool read_value(uintptr_t address, T& value);
    std::string read_string(uintptr_t address, size_t max_length = 256, bool is_wide = false);
    
    // Data structure extraction
    std::vector<ScanResult> scan_for_structures(const std::vector<MemoryPattern>& patterns);
    bool extract_pointer_chain(uintptr_t base_address, const std::vector<ptrdiff_t>& offsets, uintptr_t& result);
    
    // X4-specific scanning
    std::vector<ScanResult> scan_ships();
    std::vector<ScanResult> scan_stations();
    std::vector<ScanResult> scan_player_data();
    std::vector<ScanResult> scan_universe_objects();
    
    // Continuous monitoring
    void start_monitoring(const std::vector<MemoryPattern>& patterns, 
                         std::function<void(const ScanResult&)> callback,
                         int interval_ms = 1000);
    void stop_monitoring();

private:
    HANDLE process_handle_;
    std::vector<MEMORY_BASIC_INFORMATION> memory_regions_;
    bool monitoring_active_;
    std::thread monitoring_thread_;
    
    void refresh_memory_regions();
    std::string pattern_to_bytes(const std::string& pattern);
    std::string generate_mask(const std::string& pattern);
    bool compare_pattern(const uint8_t* data, const uint8_t* pattern, const char* mask, size_t size);
    uintptr_t find_pattern_in_region(const MEMORY_BASIC_INFORMATION& region, 
                                   const std::string& pattern, const std::string& mask);
    
    // X4-specific pattern definitions
    static std::vector<MemoryPattern> get_x4_ship_patterns();
    static std::vector<MemoryPattern> get_x4_station_patterns();
    static std::vector<MemoryPattern> get_x4_player_patterns();
};

// Template implementation
template<typename T>
bool MemoryScanner::read_value(uintptr_t address, T& value) {
    return read_memory(address, &value, sizeof(T));
}

// Utility functions
std::string format_address(uintptr_t address);
std::string format_hex_dump(const std::vector<uint8_t>& data, size_t bytes_per_line = 16);
bool is_valid_pointer(uintptr_t address);
bool is_valid_string_data(const std::string& str);

} // namespace x4::memory