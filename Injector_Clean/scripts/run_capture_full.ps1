# Run full capture: stop stale processes, start logging server, open tails, and launch game
param(
    [string]$ServerExe = "C:\Users\brend\Documents\GitHub\Injector\Phase2\bin\Debug\pipe_server_cpp.exe",
    [string]$GameExe = "C:\Program Files (x86)\Steam\steamapps\common\X4 Foundations\x4.exe",
    [string]$CaptureLog = "C:\Users\brend\Documents\GitHub\Injector\temp\pipe_server_capture.log",
    [string]$OutgoingLog = "C:\Users\brend\Documents\GitHub\Injector\temp\outgoing_ipc.log"
)

$ErrorActionPreference = 'Continue'
Write-Host "Run capture: ServerExe=$ServerExe`nGameExe=$GameExe`nCaptureLog=$CaptureLog`nOutgoingLog=$OutgoingLog"

# 1. Stop known processes
Write-Host "Stopping pipe_server_cpp and x4 if running..."
Get-Process -Name pipe_server_cpp -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
Get-Process -Name X4 -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
Start-Sleep -Milliseconds 500

# 2. Remove force-scan marker
$marker = Join-Path (Split-Path $OutgoingLog -Parent) 'force_scan_all.txt'
if (Test-Path $marker) { Remove-Item $marker -ErrorAction SilentlyContinue; Write-Host "Removed marker: $marker" }

# Ensure logs directory exists
$logDir = Split-Path $CaptureLog -Parent
New-Item -ItemType Directory -Path $logDir -Force | Out-Null

# Touch capture file so tails start immediately
if (-not (Test-Path $CaptureLog)) { "" | Out-File -FilePath $CaptureLog -Encoding utf8 }
if (-not (Test-Path $OutgoingLog)) { "" | Out-File -FilePath $OutgoingLog -Encoding utf8 }

# 3. Start server
if (Test-Path $ServerExe) {
    Write-Host "Starting server: $ServerExe"
    Start-Process -FilePath $ServerExe -WorkingDirectory (Split-Path $ServerExe -Parent) -WindowStyle Normal
    Start-Sleep -Seconds 1
} else {
    Write-Warning "Server exe not found: $ServerExe"
}

# 4. Open tail windows
Write-Host "Opening tail windows..."
Start-Process -FilePath 'pwsh' -ArgumentList "-NoProfile -ExecutionPolicy Bypass -Command Get-Content -Path '$CaptureLog' -Tail 200 -Wait" -WindowStyle Normal
Start-Process -FilePath 'pwsh' -ArgumentList "-NoProfile -ExecutionPolicy Bypass -Command Get-Content -Path '$OutgoingLog' -Tail 200 -Wait" -WindowStyle Normal

# 5. Launch game
if (Test-Path $GameExe) {
    Write-Host "Launching game: $GameExe"
    Start-Process -FilePath $GameExe -WorkingDirectory (Split-Path $GameExe -Parent)
} else {
    Write-Warning "Game exe not found: $GameExe"
}

Write-Host "Done. Tails opened and game launched (if available)."
