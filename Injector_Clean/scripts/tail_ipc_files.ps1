<#
Tail IPC logs for file-transfer / IPC events.

Usage examples:
  pwsh -NoProfile -ExecutionPolicy Bypass -File .\scripts\tail_ipc_files.ps1
  pwsh -NoProfile -ExecutionPolicy Bypass -File .\scripts\tail_ipc_files.ps1 -NewWindow
  pwsh -NoProfile -ExecutionPolicy Bypass -File .\scripts\tail_ipc_files.ps1 -SaveDir 'C:\path\to\logs' -Filter 'filename,FILE_START' -TailLines 500
#>

param(
    [string]$SaveDir = $env:X4_IPC_SAVE_DIR,
    [string]$Filter = 'FILE_START,FILE_COMPLETE,filename,\"file\",chunk,handshake,IPC,Telemetry',
    [int]$TailLines = 200,
    [switch]$NewWindow
)

$ErrorActionPreference = 'Stop'

function Find-LatestLogFile {
    param([string[]]$SearchDirs)
    foreach ($d in $SearchDirs) {
        if (-not $d) { continue }
        if (Test-Path $d) {
            $f = Get-ChildItem -Path $d -File -Filter 'x4_*.log' -ErrorAction SilentlyContinue |
                Sort-Object LastWriteTime -Descending | Select-Object -First 1
            if ($f) { return $f }
            $f = Get-ChildItem -Path $d -File -Filter '*.log' -ErrorAction SilentlyContinue |
                Sort-Object LastWriteTime -Descending | Select-Object -First 1
            if ($f) { return $f }
        }
    }
    return $null
}

# Resolve directories to check
if (-not $SaveDir -or $SaveDir -eq '') {
    $SaveDir = 'C:\Users\brend\Documents\GitHub\Injector\temp'
}

$TempLogDir = [IO.Path]::GetTempPath().TrimEnd('\') + '\X4_IPC_Logs'
$dirs = @($SaveDir, $TempLogDir)

Write-Host "Looking for IPC logs in:`n - $($dirs -join "`n - ")`n"

$log = Find-LatestLogFile -SearchDirs $dirs

if (-not $log) {
    Write-Warning "No IPC log found in the search directories. If your injector was launched without X4_IPC_LOGGING=1 or the save dir, try restarting the game using scripts\start_server_and_game.ps1."
    Write-Host "Search attempted directories:"; $dirs | ForEach-Object { Write-Host " - $_ (exists: $([IO.Directory]::Exists($_)))" }
    exit 2
}

Write-Host "Tailing log: $($log.FullName) (modified $($log.LastWriteTime))`n"

# Build regex from comma-separated filter string
$regex = ($Filter -split ',') -join '|'

if ($NewWindow) {
    # Re-run this script in a new pwsh window without -NewWindow
    $script = Join-Path -Path $PSScriptRoot -ChildPath 'tail_ipc_files.ps1'
    $argLine = "-NoProfile -ExecutionPolicy Bypass -File `"$script`" -SaveDir `"$SaveDir`" -Filter `"$Filter`" -TailLines $TailLines"
    Start-Process -FilePath 'pwsh' -ArgumentList $argLine -WindowStyle Normal
    Write-Host "Opened new PowerShell window tailing: $($log.FullName)"
    exit 0
}

try {
    # Output the last N lines first
    Get-Content -Path $log.FullName -Tail $TailLines -ErrorAction Stop |
      Where-Object { $_ -match $regex } | ForEach-Object { Write-Host $_ }

    # Then follow the file for new lines
    Get-Content -Path $log.FullName -Wait -Tail 0 |
      Where-Object { $_ -match $regex } | ForEach-Object { Write-Host $_ }
} catch {
    Write-Error "Error while tailing log: $_"
    exit 1
}
