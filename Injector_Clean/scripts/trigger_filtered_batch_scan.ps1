# Trigger a filtered batch scan (10,000 files with useful filtering)
param(
    [string]$tempDir = "C:\Users\brend\Documents\GitHub\Injector\temp"
)

Write-Host "Triggering filtered batch scan (10,000 useful files)..."

# Ensure temp directory exists
if (-not (Test-Path $tempDir)) {
    New-Item -ItemType Directory -Path $tempDir -Force | Out-Null
}

# Create marker file for filtered batch scan
$markerFile = Join-Path $tempDir "filtered_batch_scan.txt"
"filtered_batch_scan_requested" | Out-File -FilePath $markerFile -Encoding UTF8

Write-Host "Marker file created: $markerFile"
Write-Host "The game will detect this marker and start a filtered batch scan."
Write-Host "This scan will:"
Write-Host "  - Scan up to 10,000 files"
Write-Host "  - Filter out temporary/cache/backup files"
Write-Host "  - Focus on .xml, .json, .lua, .dat, .save, .log, etc."
Write-Host "  - Include files with game-related keywords"
Write-Host ""
Write-Host "Check the IPC logs for scan progress and results."