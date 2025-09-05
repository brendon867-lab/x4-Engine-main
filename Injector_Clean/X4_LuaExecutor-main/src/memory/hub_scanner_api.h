#pragma once

#include <cstdint>

// Forward declare the config struct to avoid including the full header.
// The caller and implementer must agree on the definition.
struct HubScannerConfig;

#ifdef __cplusplus
extern "C" {
#endif

// Lifecycle
void HubScanner_Initialize(const HubScannerConfig* config);
void HubScanner_Shutdown();

// Control
void HubScanner_SetEnabled(bool enabled);
bool HubScanner_IsEnabled();

// Configuration
void HubScanner_GetConfig(HubScannerConfig* config);
void HubScanner_SetConfig(const HubScannerConfig* config);

// Stats
bool HubScanner_IsInitialized();
bool HubScanner_IsHookInstalled();
uint32_t HubScanner_GetErrorCount();
uint64_t HubScanner_GetFrameCount();
uint64_t HubScanner_GetTotalObjects();
uint64_t HubScanner_GetHookAddress();

#ifdef __cplusplus
}
#endif
