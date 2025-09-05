#include "hub_scanner.h"
#include "../utils/console.h"
#include <algorithm>
#include <sstream>
#include <iomanip>

namespace x4 {
namespace memory {

// Static instance for hook callback
HubScanner* HubScanner::instance_ = nullptr;

HubScanner::HubScanner() {
    instance_ = this;
}

HubScanner::~HubScanner() {
    shutdown();
    if (instance_ == this) {
        instance_ = nullptr;
    }
}

bool HubScanner::initialize() {
    if (hook_active_) {
        return true;
    }

    // Initialize MinHook
    if (MH_Initialize() != MH_OK) {
        if (error_callback_) {
            error_callback_("Failed to initialize MinHook");
        }
        return false;
    }

    // Install the HUB hook
    if (!install_hub_hook()) {
        MH_Uninitialize();
        return false;
    }

    hook_active_ = true;
    
    if (error_callback_) {
        error_callback_("HubScanner initialized successfully");
    }
    
    return true;
}

void HubScanner::shutdown() {
    if (!hook_active_) {
        return;
    }

    uninstall_hub_hook();
    MH_Uninitialize();
    hook_active_ = false;
}

bool HubScanner::install_hub_hook() {
    // Get the .text section bounds
    uint8_t* text_start = nullptr;
    size_t text_size = 0;
    if (!get_text_section_bounds(text_start, text_size)) {
        if (error_callback_) {
            error_callback_("Failed to get .text section bounds");
        }
        return false;
    }

    // Scan for the HUB pattern
    uint8_t* target = scan_pattern(text_start, text_size, HUB_AOB);
    if (!target) {
        if (error_callback_) {
            error_callback_("Failed to find HUB pattern in memory");
        }
        return false;
    }

    hook_target_ = target;

    // Create and enable the hook
    MH_STATUS status = MH_CreateHook(target, &hub_hook_impl, (LPVOID*)&original_function_);
    if (status != MH_OK) {
        if (error_callback_) {
            std::ostringstream oss;
            oss << "Failed to create hook: " << std::hex << status;
            error_callback_(oss.str());
        }
        return false;
    }

    status = MH_EnableHook(target);
    if (status != MH_OK) {
        MH_RemoveHook(target);
        if (error_callback_) {
            std::ostringstream oss;
            oss << "Failed to enable hook: " << std::hex << status;
            error_callback_(oss.str());
        }
        return false;
    }

    if (error_callback_) {
        std::ostringstream oss;
        oss << "HUB hook installed at address: 0x" << std::hex << (uintptr_t)target;
        error_callback_(oss.str());
    }

    return true;
}

void HubScanner::uninstall_hub_hook() {
    if (hook_target_) {
        MH_DisableHook(hook_target_);
        MH_RemoveHook(hook_target_);
        hook_target_ = nullptr;
        original_function_ = nullptr;
    }
}

void __fastcall HubScanner::hub_hook_impl(void* rcx, void* rdx, void* manager, void* r9) {
    // Call original function first
    if (instance_ && instance_->original_function_) {
        instance_->original_function_(rcx, rdx, manager, r9);
    }

    // Process entities if scanning is enabled
    if (instance_ && instance_->scanning_enabled_ && manager) {
        instance_->total_hub_calls_++;
        instance_->process_manager_vectors(manager);
    }
}

void HubScanner::process_manager_vectors(void* manager) {
    for (const auto& region : MANAGER_REGIONS) {
        process_vector(manager, region.begin, region.end);
    }
}

void HubScanner::process_vector(void* manager, size_t begin_offset, size_t end_offset) {
    try {
        auto begin_ptr = *reinterpret_cast<void***>(static_cast<uint8_t*>(manager) + begin_offset);
        auto end_ptr = *reinterpret_cast<void***>(static_cast<uint8_t*>(manager) + end_offset);

        if (!begin_ptr || !end_ptr || begin_ptr >= end_ptr) {
            return;
        }

        for (auto it = begin_ptr; it < end_ptr; ++it) {
            void* object = *it;
            if (!object) continue;

            // Basic pointer validation
            if (reinterpret_cast<uintptr_t>(object) < 0x10000 || 
                reinterpret_cast<uintptr_t>(object) > 0x7FFFFFFFFFFF) {
                continue;
            }

            uint16_t type_id = get_object_type(object);
            if (type_id == 0 || !should_process_type(type_id)) {
                continue;
            }

            total_entities_++;
            unique_types_[type_id]++;

            if (entity_callback_) {
                EntityData data = extract_entity_data(object, manager, begin_offset);
                entity_callback_(data);
            }
        }
    }
    catch (...) {
        // Silently ignore memory access exceptions
    }
}

uint16_t HubScanner::get_object_type(void* object) {
    try {
        auto vtable = *reinterpret_cast<void***>(object);
        if (!vtable) return 0;

        auto get_type_fn = reinterpret_cast<GetTypeFunction>(vtable[GET_TYPE_VTABLE_SLOT]);
        if (!get_type_fn) return 0;

        return static_cast<uint16_t>(get_type_fn(object));
    }
    catch (...) {
        return 0;
    }
}

bool HubScanner::should_process_type(uint16_t type_id) {
    if (type_filter_.empty()) {
        return true; // No filter, process all types
    }
    
    return std::find(type_filter_.begin(), type_filter_.end(), type_id) != type_filter_.end();
}

HubScanner::EntityData HubScanner::extract_entity_data(void* object, void* manager, size_t offset) {
    EntityData data;
    data.object_ptr = object;
    data.type_id = get_object_type(object);
    data.manager_offset = offset;

    // Extract some raw data from the object (first 64 bytes for analysis)
    try {
        data.raw_data.resize(64);
        memcpy(data.raw_data.data(), object, 64);
    }
    catch (...) {
        data.raw_data.clear();
    }

    // Generate debug info
    std::ostringstream oss;
    oss << "Type: 0x" << std::hex << data.type_id 
        << " | Ptr: 0x" << reinterpret_cast<uintptr_t>(object)
        << " | Mgr Offset: 0x" << offset;
    data.debug_info = oss.str();

    return data;
}

// Static utility functions
uint8_t* HubScanner::scan_pattern(const uint8_t* base, size_t size, const char* pattern) {
    auto parse_hex = [](char c) -> int {
        c |= 32; // Convert to lowercase
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return 10 + c - 'a';
        return -1;
    };

    std::vector<int> pattern_bytes = parse_pattern(pattern);
    
    for (size_t i = 0; i + pattern_bytes.size() <= size; ++i) {
        bool match = true;
        for (size_t j = 0; j < pattern_bytes.size(); ++j) {
            if (pattern_bytes[j] != -1 && base[i + j] != static_cast<uint8_t>(pattern_bytes[j])) {
                match = false;
                break;
            }
        }
        if (match) {
            return const_cast<uint8_t*>(base + i);
        }
    }
    return nullptr;
}

std::vector<int> HubScanner::parse_pattern(const char* pattern) {
    std::vector<int> bytes;
    
    auto hex = [](char c) -> int {
        c |= 32;
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return 10 + c - 'a';
        return -1;
    };

    for (const char* s = pattern; *s; ) {
        if (*s == ' ') {
            ++s;
            continue;
        }
        if (s[0] == '?' && s[1] == '?') {
            bytes.push_back(-1); // Wildcard
            s += 2;
            continue;
        }
        int hi = hex(s[0]);
        int lo = hex(s[1]);
        if (hi != -1 && lo != -1) {
            bytes.push_back((hi << 4) | lo);
        }
        s += 2;
    }
    return bytes;
}

bool HubScanner::get_text_section_bounds(uint8_t*& start, size_t& size) {
    HMODULE module = GetModuleHandle(nullptr);
    if (!module) return false;

    auto base = reinterpret_cast<uint8_t*>(module);
    auto dos_header = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    if (dos_header->e_magic != IMAGE_DOS_SIGNATURE) return false;

    auto nt_header = reinterpret_cast<IMAGE_NT_HEADERS*>(base + dos_header->e_lfanew);
    if (nt_header->Signature != IMAGE_NT_SIGNATURE) return false;

    auto section = IMAGE_FIRST_SECTION(nt_header);
    for (WORD i = 0; i < nt_header->FileHeader.NumberOfSections; ++i, ++section) {
        if (memcmp(section->Name, ".text", 5) == 0) {
            start = base + section->VirtualAddress;
            size = section->Misc.VirtualSize ? section->Misc.VirtualSize : section->SizeOfRawData;
            return true;
        }
    }

    // Fallback: whole image
    start = base;
    size = nt_header->OptionalHeader.SizeOfImage;
    return true;
}

int HubScanner::parse_hex_char(char c) {
    c |= 32; // Convert to lowercase
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + c - 'a';
    return -1;
}

} // namespace memory
} // namespace x4