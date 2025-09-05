<#
Starts the IPC pipe server, engine (discovery mode), game (if found), triggers a filtered batch scan,
and tails the engine log for live feedback.

Usage: run from PowerShell
  .\scripts\start_game_and_discovery_scan.ps1

Adjust variables below if your build paths differ.
#>

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

# Repo root is two levels up from this script (scripts/ folder)
$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Definition
$RepoRoot = Split-Path -Parent $ScriptDir
Write-Host "Repo root: $RepoRoot"

# Pipe server executable candidates
# Build pipe server candidate paths
$pipeCandidates = @()
$p1 = Join-Path $RepoRoot 'Phase2\bin\Release\pipe_server_cpp.exe'
if (Test-Path $p1) { $pipeCandidates += $p1 }
$p2 = Join-Path $RepoRoot 'Phase2\bin\Debug\pipe_server_cpp.exe'
if (Test-Path $p2) { $pipeCandidates += $p2 }

# Engine deployment directory
$EngineDir = Join-Path $RepoRoot 'Test_engine'
$EngineExe = Join-Path $EngineDir 'engine.exe'
$EngineLog = Join-Path $EngineDir 'engine_discovery.log'

# Game executable candidates (common install locations/names)
$gameCandidates = @( 
    'C:\Program Files (x86)\Steam\steamapps\common\X4 Foundations\X4.exe',
    'C:\Program Files (x86)\Steam\steamapps\common\X4 Foundations\X4.exe64',
    'C:\Program Files (x86)\Steam\steamapps\common\X4 Foundations\x4.exe',
    'C:\Program Files (x86)\Steam\steamapps\common\X4 Foundations\X4.exe' # duplicate for safety
) | Where-Object { Test-Path $_ }

# Marker script to trigger filtered batch scan
$TriggerFilteredBatchScript = Join-Path $RepoRoot 'scripts\trigger_filtered_batch_scan.ps1'

# Ensure engine dir exists and engine binary present
if (-not (Test-Path $EngineExe)) {
    Write-Error "Engine executable not found at: $EngineExe"; return
}

# Start pipe server if a candidate exists and not already running
if ($pipeCandidates.Count -gt 0) {
    $pipePath = $pipeCandidates[0]
    $proc = Get-Process -Name pipe_server_cpp -ErrorAction SilentlyContinue
    if (-not $proc) {
        Write-Host "Starting pipe server: $pipePath"
        Start-Process -FilePath $pipePath -WindowStyle Hidden | Out-Null
        Start-Sleep -Seconds 1
    } else {
        Write-Host "Pipe server already running (PID=$($proc.Id))"
    }
} else {
    Write-Warning "No pipe_server_cpp.exe found in expected locations. Ensure pipe server is running."
}

# Start engine in discovery mode (background) using pwsh so output is captured to a log
Write-Host "Starting engine in discovery mode (background). Log: $EngineLog"
# Ensure engine log folder exists
if (-not (Test-Path $EngineDir)) { New-Item -ItemType Directory -Path $EngineDir -Force | Out-Null }

# Build the command to run inside pwsh
$pwshCmd = "Set-Location -LiteralPath '$EngineDir'; .\engine.exe --discovery 2>&1 | Tee-Object -FilePath '$EngineLog'"
# Check if engine is already running
$existing = Get-Process -Name engine -ErrorAction SilentlyContinue
if ($existing) {
    Write-Host "An engine process is already running (PID=$($existing.Id)). Skipping start." 
} else {
    Start-Process -FilePath (Get-Command pwsh).Source -ArgumentList '-NoProfile','-Command',$pwshCmd -WorkingDirectory $EngineDir -WindowStyle Hidden | Out-Null
    Start-Sleep -Seconds 1
}

# Wait for the engine to create a connection to the pipe (or the pipe server to exist)
$pipeName = 'X4_AI_Pipe'
$maxWait = 30
$waited = 0
Write-Host "Waiting up to $maxWait seconds for pipe \\.\\pipe\$pipeName to appear..."
while ($waited -lt $maxWait) {
    $pipes = Get-ChildItem -Path '\\.\\pipe\\' -ErrorAction SilentlyContinue | Where-Object { $_.Name -eq $pipeName }
    if ($pipes) { Write-Host "Pipe found."; break }
    Start-Sleep -Seconds 1; $waited++
}
if ($waited -ge $maxWait) { Write-Warning "Pipe did not appear within timeout. The engine may still connect later." }

# Optionally start the game if found
if ($gameCandidates.Count -gt 0) {
    $gameExe = $gameCandidates[0]
    $gameProc = Get-Process -Name 'X4' -ErrorAction SilentlyContinue
    if (-not $gameProc) {
        Write-Host "Starting game: $gameExe"
        Start-Process -FilePath $gameExe -WorkingDirectory (Split-Path $gameExe) | Out-Null
        Start-Sleep -Seconds 3
    } else {
        Write-Host "Game already running (PID=$($gameProc.Id))."
    }
} else {
    Write-Warning "No game executable found in standard locations. If you want the script to launch the game, update the script's game candidates." 
}

# Trigger a filtered batch scan via marker script if available; fallback to creating a marker file
if (Test-Path $TriggerFilteredBatchScript) {
    Write-Host "Triggering filtered batch scan via script: $TriggerFilteredBatchScript"
    & $TriggerFilteredBatchScript
} else {
    $marker = Join-Path $RepoRoot 'temp\filtered_batch_scan.txt'
    Write-Host "Marker script not found; creating marker file: $marker"
    "filtered_batch_scan_requested" | Out-File -FilePath $marker -Encoding UTF8
}

Write-Host "Scan triggered. Tailing engine log now (press Ctrl+C to stop):"
Get-Content -Path $EngineLog -Wait -Tail 50
