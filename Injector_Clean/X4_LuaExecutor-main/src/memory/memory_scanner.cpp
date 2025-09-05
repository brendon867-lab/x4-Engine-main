#include "memory_scanner.h"
#include <sstream>
#include <iomanip>
#include <thread>
#include <chrono>
#include <algorithm>
#include <TlHelp32.h>
#include <Psapi.h>

namespace x4::memory {

MemoryScanner::MemoryScanner(HANDLE process) 
    : process_handle_(process), monitoring_active_(false) {
    refresh_memory_regions();
}

MemoryScanner::~MemoryScanner() {
    stop_monitoring();
}

void MemoryScanner::refresh_memory_regions() {
    memory_regions_.clear();
    
    MEMORY_BASIC_INFORMATION mbi;
    uintptr_t address = 0;
    
    while (VirtualQueryEx(process_handle_, (LPCVOID)address, &mbi, sizeof(mbi))) {
        if (mbi.State == MEM_COMMIT && 
            (mbi.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE))) {
            memory_regions_.push_back(mbi);
        }
        address = (uintptr_t)mbi.BaseAddress + mbi.RegionSize;
    }
}

std::string MemoryScanner::pattern_to_bytes(const std::string& pattern) {
    std::string bytes;
    std::istringstream iss(pattern);
    std::string hex;
    
    while (iss >> hex) {
        if (hex == "?" || hex == "??") {
            bytes.push_back(0x00); // Placeholder for wildcard
        } else {
            bytes.push_back((uint8_t)std::stoul(hex, nullptr, 16));
        }
    }
    return bytes;
}

std::string MemoryScanner::generate_mask(const std::string& pattern) {
    std::string mask;
    std::istringstream iss(pattern);
    std::string hex;
    
    while (iss >> hex) {
        if (hex == "?" || hex == "??") {
            mask.push_back('?');
        } else {
            mask.push_back('x');
        }
    }
    return mask;
}

bool MemoryScanner::compare_pattern(const uint8_t* data, const uint8_t* pattern, const char* mask, size_t size) {
    for (size_t i = 0; i < size; ++i) {
        if (mask[i] == 'x' && data[i] != pattern[i]) {
            return false;
        }
    }
    return true;
}

uintptr_t MemoryScanner::find_pattern_in_region(const MEMORY_BASIC_INFORMATION& region, 
                                               const std::string& pattern, const std::string& mask) {
    std::string pattern_bytes = pattern_to_bytes(pattern);
    std::string search_mask = mask.empty() ? generate_mask(pattern) : mask;
    
    if (pattern_bytes.size() != search_mask.size()) {
        return 0;
    }
    
    SIZE_T bytes_read;
    std::vector<uint8_t> buffer(region.RegionSize);
    
    if (!ReadProcessMemory(process_handle_, region.BaseAddress, buffer.data(), region.RegionSize, &bytes_read)) {
        return 0;
    }
    
    for (size_t i = 0; i <= bytes_read - pattern_bytes.size(); ++i) {
        if (compare_pattern(&buffer[i], (uint8_t*)pattern_bytes.data(), search_mask.c_str(), pattern_bytes.size())) {
            return (uintptr_t)region.BaseAddress + i;
        }
    }
    
    return 0;
}

std::vector<uintptr_t> MemoryScanner::scan_pattern(const std::string& pattern, const std::string& mask) {
    std::vector<uintptr_t> results;
    
    for (const auto& region : memory_regions_) {
        uintptr_t found = find_pattern_in_region(region, pattern, mask);
        if (found != 0) {
            results.push_back(found);
        }
    }
    
    return results;
}

std::vector<uintptr_t> MemoryScanner::scan_pattern_in_module(const std::string& module_name, 
                                                           const std::string& pattern, const std::string& mask) {
    std::vector<uintptr_t> results;
    HMODULE module = GetModuleHandleA(module_name.c_str());
    
    if (!module) {
        return results;
    }
    
    MODULEINFO mod_info;
    if (!GetModuleInformation(process_handle_, module, &mod_info, sizeof(mod_info))) {
        return results;
    }
    
    MEMORY_BASIC_INFORMATION region;
    region.BaseAddress = mod_info.lpBaseOfDll;
    region.RegionSize = mod_info.SizeOfImage;
    
    uintptr_t found = find_pattern_in_region(region, pattern, mask);
    if (found != 0) {
        results.push_back(found);
    }
    
    return results;
}

bool MemoryScanner::read_memory(uintptr_t address, void* buffer, size_t size) {
    SIZE_T bytes_read;
    return ReadProcessMemory(process_handle_, (LPCVOID)address, buffer, size, &bytes_read) && bytes_read == size;
}

std::string MemoryScanner::read_string(uintptr_t address, size_t max_length, bool is_wide) {
    // Validate address and max_length first
    if (!is_valid_pointer(address) || max_length == 0 || max_length > 65536) {
        return "";
    }
    
    if (is_wide) {
        std::vector<wchar_t> buffer(max_length + 1, L'\0');
        if (read_memory(address, buffer.data(), max_length * sizeof(wchar_t))) {
            buffer[max_length] = L'\0'; // Ensure null termination
            
            // Find actual string length to avoid processing garbage data
            size_t actual_length = 0;
            for (size_t i = 0; i < max_length; ++i) {
                if (buffer[i] == L'\0') {
                    actual_length = i;
                    break;
                }
                // Check for invalid wide characters
                if (buffer[i] > 0xD7FF && buffer[i] < 0xE000) {
                    // Invalid surrogate pair range
                    return "";
                }
                if (buffer[i] > 0x10FFFF) {
                    // Beyond valid Unicode range
                    return "";
                }
            }
            
            if (actual_length == 0) {
                return "";
            }
            
            std::wstring wide_str(buffer.data(), actual_length);
            // Convert to UTF-8 safely
            std::string result;
            result.reserve(actual_length * 2); // Reserve reasonable space
            for (wchar_t wc : wide_str) {
                if (wc <= 0x7F) {
                    result += static_cast<char>(wc);
                } else if (wc <= 0x7FF) {
                    result += static_cast<char>(0xC0 | (wc >> 6));
                    result += static_cast<char>(0x80 | (wc & 0x3F));
                } else {
                    result += static_cast<char>(0xE0 | (wc >> 12));
                    result += static_cast<char>(0x80 | ((wc >> 6) & 0x3F));
                    result += static_cast<char>(0x80 | (wc & 0x3F));
                }
            }
            return result;
        }
    } else {
        std::vector<char> buffer(max_length + 1, '\0');
        if (read_memory(address, buffer.data(), max_length)) {
            buffer[max_length] = '\0'; // Ensure null termination
            
            // Find actual string length and validate characters
            size_t actual_length = 0;
            for (size_t i = 0; i < max_length; ++i) {
                if (buffer[i] == '\0') {
                    actual_length = i;
                    break;
                }
                // Check for printable ASCII or common extended ASCII
                unsigned char c = static_cast<unsigned char>(buffer[i]);
                if (c < 0x20 && c != 0x09 && c != 0x0A && c != 0x0D) {
                    // Invalid control character (except tab, LF, CR)
                    return "";
                }
                if (c >= 0x80 && c <= 0x9F) {
                    // Invalid control characters in extended ASCII
                    return "";
                }
            }
            
            if (actual_length == 0) {
                return "";
            }
            
            return std::string(buffer.data(), actual_length);
        }
    }
    return "";
}

bool MemoryScanner::extract_pointer_chain(uintptr_t base_address, const std::vector<ptrdiff_t>& offsets, uintptr_t& result) {
    uintptr_t current = base_address;
    
    for (size_t i = 0; i < offsets.size(); ++i) {
        if (i < offsets.size() - 1) {
            // Dereference pointer and add offset
            if (!read_value(current + offsets[i], current)) {
                return false;
            }
            if (!is_valid_pointer(current)) {
                return false;
            }
        } else {
            // Final offset - just add to current address
            current += offsets[i];
        }
    }
    
    result = current;
    return true;
}

std::vector<MemoryScanner::ScanResult> MemoryScanner::scan_for_structures(const std::vector<MemoryPattern>& patterns) {
    std::vector<ScanResult> results;
    
    for (const auto& pattern : patterns) {
        auto addresses = scan_pattern(pattern.pattern, pattern.mask);
        
        for (uintptr_t addr : addresses) {
            ScanResult result;
            result.address = addr + pattern.offset;
            result.size = pattern.data_size;
            result.description = pattern.name;
            result.data.resize(pattern.data_size);
            
            if (read_memory(result.address, result.data.data(), result.size)) {
                results.push_back(result);
            }
        }
    }
    
    return results;
}

// X4-specific scanning patterns
std::vector<MemoryScanner::MemoryPattern> MemoryScanner::get_x4_ship_patterns() {
    return {
        // Common ship object patterns (these are examples - would need actual X4 analysis)
        {"Ship_Name", "48 8B 0D ? ? ? ? 48 85 C9 74 ? 48 8B 01", "", 3, 256},
        {"Ship_Position", "F3 0F 10 05 ? ? ? ? F3 0F 11 45", "", 4, 12}, // 3 floats (x,y,z)
        {"Ship_Health", "F3 0F 10 0D ? ? ? ? F3 0F 59 C8", "", 4, 4},   // 1 float
        {"Ship_Shield", "F3 0F 10 15 ? ? ? ? F3 0F 58 D1", "", 4, 4},   // 1 float
    };
}

std::vector<MemoryScanner::MemoryPattern> MemoryScanner::get_x4_station_patterns() {
    return {
        {"Station_Name", "48 8B 15 ? ? ? ? 48 85 D2 74 ? 48 8B 02", "", 3, 256},
        {"Station_Position", "F3 0F 10 1D ? ? ? ? F3 0F 11 5D", "", 4, 12},
        {"Station_Owner", "48 8B 0D ? ? ? ? 48 85 C9 75 ? 48 8B 0D", "", 3, 8},
    };
}

std::vector<MemoryScanner::MemoryPattern> MemoryScanner::get_x4_player_patterns() {
    return {
        {"Player_Credits", "48 8B 0D ? ? ? ? 48 63 D2 48 8B 04 D1", "", 3, 8},
        {"Player_Ship", "48 8B 15 ? ? ? ? 48 85 D2 0F 84 ? ? ? ?", "", 3, 8},
        {"Player_Position", "F3 0F 10 05 ? ? ? ? F3 0F 10 0D ? ? ? ?", "", 4, 12},
    };
}

std::vector<MemoryScanner::ScanResult> MemoryScanner::scan_ships() {
    return scan_for_structures(get_x4_ship_patterns());
}

std::vector<MemoryScanner::ScanResult> MemoryScanner::scan_stations() {
    return scan_for_structures(get_x4_station_patterns());
}

std::vector<MemoryScanner::ScanResult> MemoryScanner::scan_player_data() {
    return scan_for_structures(get_x4_player_patterns());
}

std::vector<MemoryScanner::ScanResult> MemoryScanner::scan_universe_objects() {
    std::vector<ScanResult> results;
    
    // Combine all scans
    auto ships = scan_ships();
    auto stations = scan_stations();
    auto player = scan_player_data();
    
    results.insert(results.end(), ships.begin(), ships.end());
    results.insert(results.end(), stations.begin(), stations.end());
    results.insert(results.end(), player.begin(), player.end());
    
    return results;
}

void MemoryScanner::start_monitoring(const std::vector<MemoryPattern>& patterns, 
                                    std::function<void(const ScanResult&)> callback,
                                    int interval_ms) {
    if (monitoring_active_) {
        stop_monitoring();
    }
    
    monitoring_active_ = true;
    monitoring_thread_ = std::thread([this, patterns, callback, interval_ms]() {
        while (monitoring_active_) {
            auto results = scan_for_structures(patterns);
            for (const auto& result : results) {
                callback(result);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(interval_ms));
        }
    });
}

void MemoryScanner::stop_monitoring() {
    if (monitoring_active_) {
        monitoring_active_ = false;
        if (monitoring_thread_.joinable()) {
            monitoring_thread_.join();
        }
    }
}

// Utility functions
std::string format_address(uintptr_t address) {
    std::ostringstream oss;
    oss << "0x" << std::hex << std::uppercase << address;
    return oss.str();
}

std::string format_hex_dump(const std::vector<uint8_t>& data, size_t bytes_per_line) {
    std::ostringstream oss;
    
    for (size_t i = 0; i < data.size(); i += bytes_per_line) {
        oss << std::hex << std::setfill('0') << std::setw(8) << i << ": ";
        
        // Hex bytes
        for (size_t j = 0; j < bytes_per_line && i + j < data.size(); ++j) {
            oss << std::hex << std::setfill('0') << std::setw(2) << (int)data[i + j] << " ";
        }
        
        // Padding for short lines
        for (size_t j = data.size() - i; j < bytes_per_line; ++j) {
            oss << "   ";
        }
        
        oss << " ";
        
        // ASCII representation
        for (size_t j = 0; j < bytes_per_line && i + j < data.size(); ++j) {
            char c = data[i + j];
            oss << (isprint(c) ? c : '.');
        }
        
        oss << "\n";
    }
    
    return oss.str();
}

bool is_valid_pointer(uintptr_t address) {
    // Basic pointer validation - check if it's in user space and not null
    if (address <= 0x10000 || address >= 0x7FFFFFFFFFFF) {
        return false;
    }
    
    // Check if address is aligned (at least 4-byte aligned for basic structures)
    if (address % 4 != 0) {
        return false;
    }
    
    // Additional validation - avoid known bad address ranges
    if ((address >= 0x80000000 && address <= 0x8FFFFFFF) ||  // Common invalid range
        (address >= 0xC0000000 && address <= 0xCFFFFFFF)) {  // Another common invalid range
        return false;
    }
    
    return true;
}

bool is_valid_string_data(const std::string& str) {
    // Check for empty or overly long strings
    if (str.empty() || str.length() > 1024) {
        return false;
    }
    
    // Check for null bytes in the middle of the string
    if (str.find('\0') != std::string::npos) {
        return false;
    }
    
    // Count valid characters
    size_t valid_chars = 0;
    size_t total_chars = str.length();
    
    for (char c : str) {
        unsigned char uc = static_cast<unsigned char>(c);
        
        // Allow printable ASCII, space, and common control chars
        if ((uc >= 0x20 && uc <= 0x7E) ||  // Printable ASCII
            uc == 0x09 || uc == 0x0A || uc == 0x0D ||  // Tab, LF, CR
            (uc >= 0xA0 && uc <= 0xFF)) {  // Extended ASCII (basic Latin-1)
            valid_chars++;
        }
    }
    
    // Require at least 70% valid characters for strings longer than 2 chars
    if (total_chars > 2 && (valid_chars * 100 / total_chars) < 70) {
        return false;
    }
    
    // Additional checks for suspicious patterns
    if (str.find("@@@@") != std::string::npos ||  // Common garbage pattern
        str.find("%%%%") != std::string::npos ||
        str.find("????") != std::string::npos) {
        return false;
    }
    
    return true;
}

} // namespace x4::memory