# Trigger different scan modes and tail the IPC log
param(
    [int]$Seconds = 8,
    [ValidateSet("full", "filtered_batch", "filtered_full", "batch")]
    [string]$ScanMode = "filtered_batch"
)

$tempDir = 'C:\Users\brend\Documents\GitHub\Injector\temp'
$log = 'C:\temp\X4_IPC_Logs\x4_injector.log'

# Ensure temp directory exists
if (-not (Test-Path $tempDir)) {
    New-Item -ItemType Directory -Path $tempDir -Force | Out-Null
}

# Create appropriate marker file based on scan mode
switch ($ScanMode) {
    "full" { 
        $marker = Join-Path $tempDir "force_scan_all.txt"
        $description = "Full unfiltered scan (up to 50,000 files)"
    }
    "filtered_batch" { 
        $marker = Join-Path $tempDir "filtered_batch_scan.txt"
        $description = "Filtered batch scan (10,000 useful files)"
    }
    "filtered_full" { 
        $marker = Join-Path $tempDir "filtered_full_scan.txt"
        $description = "Filtered full scan (100,000 useful files)"
    }
    "batch" { 
        $marker = Join-Path $tempDir "batch_scan.txt"
        $description = "Basic batch scan (100 files)"
    }
}

Set-Content -Path $marker -Value ("$ScanMode scan at " + (Get-Date).ToString()) -Force
Write-Host "Marker written: $marker"
Write-Host "Scan mode: $description"

$start = 0
if (Test-Path $log) { $start = (Get-Content $log).Count }
Write-Host "Tailing $log for $Seconds seconds..."
$iterations = [math]::Ceiling($Seconds * 2)
for ($i = 0; $i -lt $iterations; $i++) {
    if (Test-Path $log) {
        $lines = Get-Content $log
        if ($lines.Count -gt $start) {
            $new = $lines[$start..($lines.Count - 1)]
            $new | ForEach-Object { Write-Host $_ }
            $start = $lines.Count
        }
    }
    Start-Sleep -Milliseconds 500
}
Write-Host 'Done.'
