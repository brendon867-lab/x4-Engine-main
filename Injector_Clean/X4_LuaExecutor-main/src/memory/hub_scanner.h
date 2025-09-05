#pragma once

#include <Windows.h>
#include <vector>
#include <functional>
#include <memory>
#include <atomic>
#include <string>
#include <unordered_map>
#include <MinHook.h>

namespace x4::memory {

/**
 * HUB Scanner - Hooks into X4's central object management hub
 * to continuously monitor and extract entity data
 */
class HubScanner {
public:
    struct EntityData {
        void* object_ptr;
        uint16_t type_id;
        uintptr_t manager_offset;
        std::vector<uint8_t> raw_data;
        std::string debug_info;
    };

    using EntityCallback = std::function<void(const EntityData&)>;
    using ErrorCallback = std::function<void(const std::string&)>;

    HubScanner();
    ~HubScanner();

    // Scanner control
    bool initialize();
    void shutdown();
    bool is_active() const { return hook_active_; }

    // Configuration
    void set_entity_callback(EntityCallback callback) { entity_callback_ = callback; }
    void set_error_callback(ErrorCallback callback) { error_callback_ = callback; }
    void set_scanning_enabled(bool enabled) { scanning_enabled_ = enabled; }
    void set_type_filter(const std::vector<uint16_t>& types) { type_filter_ = types; }

    // Statistics
    uint64_t get_total_calls() const { return total_hub_calls_; }
    uint64_t get_entities_found() const { return total_entities_; }
    size_t get_unique_types() const { return unique_types_.size(); }

private:
    // Pattern and scanning
    static constexpr const char* HUB_AOB = 
        "48 89 5C 24 ?? 55 56 57 41 54 41 55 41 56 41 57 "
        "48 8D 6C 24 ?? 48 81 EC ?? ?? ?? ?? 48 8B 05 ?? ?? ?? ?? 48 33 C4 "
        "48 89 45 ?? 48 8D 05 ?? ?? ?? ?? C7 41 08 01 00 01 00 33 FF "
        "48 89 01 48 89 79 0C 49 8B D9 4D 8B F0";

    // Manager vector offsets (X4 game structure specific)
    static constexpr struct { size_t begin, end; } MANAGER_REGIONS[] = {
        {0x250, 0x258}, {0x2E0, 0x2E8}, {0x2E4, 0x2EC},
        {0x2EC, 0x2F4}, {0x2F4, 0x2FC}, {0x408, 0x410}, {0x638, 0x640}
    };

    // Hook function signatures
    using HubFunction = void(__fastcall*)(void*, void*, void*, void*);
    using GetTypeFunction = uint32_t(__fastcall*)(void*);
    static constexpr size_t GET_TYPE_VTABLE_SLOT = 1;

    // Memory scanning utilities
    static uint8_t* scan_pattern(const uint8_t* base, size_t size, const char* pattern);
    static bool get_text_section_bounds(uint8_t*& start, size_t& size);
    static int parse_hex_char(char c);
    static std::vector<int> parse_pattern(const char* pattern);

    // Hook management
    bool install_hub_hook();
    void uninstall_hub_hook();
    static void __fastcall hub_hook_impl(void* rcx, void* rdx, void* manager, void* r9);

    // Entity processing
    void process_manager_vectors(void* manager);
    void process_vector(void* manager, size_t begin_offset, size_t end_offset);
    uint16_t get_object_type(void* object);
    bool should_process_type(uint16_t type_id);
    EntityData extract_entity_data(void* object, void* manager, size_t offset);

    // State
    std::atomic<bool> hook_active_{false};
    std::atomic<bool> scanning_enabled_{true};
    
    // Hook data
    void* hook_target_ = nullptr;
    HubFunction original_function_ = nullptr;
    
    // Callbacks
    EntityCallback entity_callback_;
    ErrorCallback error_callback_;
    
    // Filtering
    std::vector<uint16_t> type_filter_;
    
    // Statistics
    std::atomic<uint64_t> total_hub_calls_{0};
    std::atomic<uint64_t> total_entities_{0};
    std::unordered_map<uint16_t, uint64_t> unique_types_;

    // Singleton for hook callback
    static HubScanner* instance_;
};

} // namespace x4::memory