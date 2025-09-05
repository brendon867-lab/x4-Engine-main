# Test the new filtered scan modes
param(
    [ValidateSet("filtered_batch", "filtered_full", "batch", "full")]
    [string]$Mode = "filtered_batch"
)

Write-Host "Testing new scan mode: $Mode" -ForegroundColor Green
Write-Host ""

switch ($Mode) {
    "filtered_batch" {
        Write-Host "Filtered Batch Scan (10,000 useful files):" -ForegroundColor Cyan
        Write-Host "- Filters out .tmp, .cache, .bak files"
        Write-Host "- Includes .xml, .json, .lua, .dat, .save, .log files"
        Write-Host "- Includes files with game keywords (x4, save, ship, etc.)"
        Write-Host "- Limited to 10,000 files for quick analysis"
        & "C:\Users\brend\Documents\GitHub\Injector\scripts\trigger_filtered_batch_scan.ps1"
    }
    "filtered_full" {
        Write-Host "Filtered Full Scan (100,000 useful files):" -ForegroundColor Cyan
        Write-Host "- Same filtering as batch scan"
        Write-Host "- But scans up to 100,000 files for comprehensive coverage"
        Write-Host "- Still much faster than unfiltered full scan"
        & "C:\Users\brend\Documents\GitHub\Injector\scripts\trigger_filtered_full_scan.ps1"
    }
    "batch" {
        Write-Host "Basic Batch Scan (100 files):" -ForegroundColor Cyan
        Write-Host "- No filtering, just limits to first 100 files found"
        Write-Host "- Good for quick testing"
        & "C:\Users\brend\Documents\GitHub\Injector\scripts\trigger_and_tail_scan.ps1" -ScanMode batch -Seconds 5
    }
    "full" {
        Write-Host "Full Unfiltered Scan (50,000 files):" -ForegroundColor Cyan
        Write-Host "- Original scan mode, no filtering"
        Write-Host "- Can produce a lot of noise"
        & "C:\Users\brend\Documents\GitHub\Injector\scripts\trigger_and_tail_scan.ps1" -ScanMode full -Seconds 10
    }
}

Write-Host ""
Write-Host "Check the IPC logs to see the scan results:" -ForegroundColor Yellow
Write-Host "  C:\temp\X4_IPC_Logs\x4_injector.log"