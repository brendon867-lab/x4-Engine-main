#pragma once

#include <Windows.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Probe result structure
typedef struct {
    bool ok;
    char value[512];
    float confidence;
    char error[256];
} ProbeResult;

// Position structure
typedef struct {
    float x, y, z;
} Position;

// Ship data structure
typedef struct {
    char name[128];
    Position position;
    float health;
    float shield;
    char owner[64];
} ShipData;

// Enum entry structure
typedef struct {
    char key[32];
    char name[128];
} EnumEntry;

// Exported functions for Lua interface
__declspec(dllexport) bool read_memory_at_address(const char* address_str, int offset, int maxlen, const char* fmt, ProbeResult* result);
__declspec(dllexport) bool get_ship_coordinates(const char* ship_id, int window_s, ProbeResult* result);
__declspec(dllexport) int dump_enum_table(const char* table_name, EnumEntry* entries, int max_entries);
__declspec(dllexport) bool trigger_memory_scan();
__declspec(dllexport) bool extract_game_state(ShipData* ships, int max_ships, int* ship_count);

#ifdef __cplusplus
}
#endif