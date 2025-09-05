#pragma once

#include <cstdint>

// Trigger a background force-scan that emits scan messages to the IPC logger.
void TriggerForceScan();
// Trigger a background batch file-scan that emits up to `batch_size` file entries.
// Default batch size is 100.
void TriggerBatchScan(size_t batch_size = 100);
// Trigger a filtered batch scan (10,000 items with useful file filters)
void TriggerFilteredBatchScan();
// Trigger a filtered full scan (with file filters to reduce noise)
void TriggerFilteredFullScan();

// Low-impact overnight scanner - very gentle, runs continuously until stopped
void TriggerOvernightScan();
// Stop overnight scanner
void StopOvernightScan();

// Scan filter statistics (for UI display)
void GetScanFilterStats(uint64_t &matched, uint64_t &filtered);
void ResetScanFilterStats();
// Enable/disable runtime filter globally (ignores file when disabled)
void SetScanFilterEnabled(bool enabled);
bool GetScanFilterEnabled();
// Run a synchronous dry-run count (no logging, no stat increments)
// Returns false on error
bool ScanFilterDryRun(uint64_t &total, uint64_t &matched, uint64_t &exExt, uint64_t &exInc, uint64_t &exExc, uint64_t &exSize);
