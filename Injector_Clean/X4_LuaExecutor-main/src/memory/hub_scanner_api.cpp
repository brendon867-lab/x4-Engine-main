#include "hub_scanner_api.h"
#include "hub_scanner_v2.h"
#include <memory>

// This is the single global instance of the scanner.
// It's managed by the Initialize/Shutdown functions.
HubScanner* g_scanner_instance = nullptr;

void HubScanner_Initialize(const HubScannerConfig* config) {
    if (g_scanner_instance) {
        return;
    }
    g_scanner_instance = new HubScanner();
    if (g_scanner_instance && config) {
        g_scanner_instance->Initialize(*config);
    }
}

void HubScanner_Shutdown() {
    if (g_scanner_instance) {
        g_scanner_instance->Shutdown();
        delete g_scanner_instance;
        g_scanner_instance = nullptr;
    }
}

void HubScanner_SetEnabled(bool enabled) {
    if (g_scanner_instance) {
        g_scanner_instance->SetEnabled(enabled);
    }
}

bool HubScanner_IsEnabled() {
    return g_scanner_instance ? g_scanner_instance->IsEnabled() : false;
}

void HubScanner_GetConfig(HubScannerConfig* config) {
    if (g_scanner_instance && config) {
        *config = g_scanner_instance->GetConfig();
    }
}

void HubScanner_SetConfig(const HubScannerConfig* config) {
    if (g_scanner_instance && config) {
        g_scanner_instance->SetConfig(*config);
    }
}

bool HubScanner_IsInitialized() {
    return g_scanner_instance ? g_scanner_instance->IsInitialized() : false;
}

bool HubScanner_IsHookInstalled() {
    return g_scanner_instance ? g_scanner_instance->IsHookInstalled() : false;
}

uint32_t HubScanner_GetErrorCount() {
    return g_scanner_instance ? g_scanner_instance->GetErrorCount() : 0;
}

uint64_t HubScanner_GetFrameCount() {
    return g_scanner_instance ? g_scanner_instance->GetFrameCount() : 0;
}

uint64_t HubScanner_GetTotalObjects() {
    return g_scanner_instance ? g_scanner_instance->GetTotalObjects() : 0;
}

uint64_t HubScanner_GetHookAddress() {
    return g_scanner_instance ? g_scanner_instance->GetHookAddress() : 0;
}
