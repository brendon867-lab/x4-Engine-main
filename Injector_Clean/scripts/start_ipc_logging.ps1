param(
    [int]$TailLines = 20
)

# Enable IPC logging for current process (useful when launching child process from this shell)
$env:X4_IPC_LOGGING = '1'
Write-Host "X4_IPC_LOGGING set to 1 for this process. Launch the game from this shell to enable logging."

# Wait for a log file to appear then tail
$pattern = Join-Path $env:TEMP 'x4_ipc_injector_*.log'
Write-Host "Waiting for IPC log file matching: $pattern"
while (-not (Get-ChildItem -Path $env:TEMP -Filter 'x4_ipc_injector_*.log' -ErrorAction SilentlyContinue)) {
    Start-Sleep -Seconds 1
}

$log = Get-ChildItem -Path $env:TEMP -Filter 'x4_ipc_injector_*.log' | Sort-Object LastWriteTime -Descending | Select-Object -First 1
Write-Host "Tailing $($log.FullName)"
Get-Content $log.FullName -Wait -Tail $TailLines
