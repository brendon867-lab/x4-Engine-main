param(
    [string]$GamePath = 'C:\Program Files (x86)\Steam\steamapps\common\X4 Foundations\x4.exe',
    [string]$ServerPath = 'C:\Users\brend\Documents\GitHub\Injector\Phase2\bin\Release\pipe_server_cpp.exe',
    [string]$SaveDir = 'C:\Users\brend\Documents\GitHub\Injector\temp',
    [int]$ServerStartupDelaySec = 2,
    [switch]$NoLaunchGame,
    [switch]$NoTailWindow,
    [switch]$RebuildInjector
)

$ErrorActionPreference = 'Stop'
Write-Host "=== X4 IPC Launcher ==="
Write-Host "GamePath: $GamePath"
Write-Host "ServerPath: $ServerPath"
Write-Host "SaveDir: $SaveDir"
Write-Host "RebuildInjector: $RebuildInjector"
Write-Host ""

# Optional: rebuild the injector DLL
if ($RebuildInjector) {
    Write-Host "Rebuilding injector DLL..."
    $luaExecutorPath = Join-Path $PSScriptRoot "..\X4_LuaExecutor-main"
    if (Test-Path $luaExecutorPath) {
        Push-Location $luaExecutorPath
        try {
            $msbuildPath = "C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe"
            if (Test-Path $msbuildPath) {
                & "$msbuildPath" "LuaExecutor.sln" /p:Configuration=Release /p:Platform=x64 /verbosity:minimal
                $dllPath = "x64\Release\LuaExecutor.dll"
                $asiPath = "C:\Program Files (x86)\Steam\steamapps\common\X4 Foundations\LuaExecutor.asi"
                if (Test-Path $dllPath) {
                    Copy-Item -Path $dllPath -Destination $asiPath -Force
                    Write-Host "Injector rebuilt and deployed to: $asiPath"
                } else {
                    Write-Warning "Build succeeded but DLL not found at: $dllPath"
                }
            } else {
                Write-Warning "MSBuild not found at: $msbuildPath"
            }
        } catch {
            Write-Warning "Failed to rebuild injector: $_"
        } finally {
            Pop-Location
        }
    } else {
        Write-Warning "LuaExecutor path not found: $luaExecutorPath"
    }
    Write-Host ""
}

# Ensure save/log directory exists
if (-not (Test-Path -Path $SaveDir)) {
    Write-Host "Creating save directory: $SaveDir"
    New-Item -ItemType Directory -Path $SaveDir -Force | Out-Null
}

# Export environment variables for IPC logger
$env:X4_IPC_SAVE_DIR = $SaveDir
$env:X4_IPC_LOGGING = '1'
Write-Host "Environment variables set: X4_IPC_SAVE_DIR=$env:X4_IPC_SAVE_DIR, X4_IPC_LOGGING=$env:X4_IPC_LOGGING"

# Start the pipe server
if (-not (Test-Path -Path $ServerPath)) {
    Write-Error "Pipe server executable not found: $ServerPath"
    exit 1
}

Write-Host "Starting pipe server: $ServerPath"
$serverProc = Start-Process -FilePath $ServerPath -WindowStyle Hidden -PassThru
Write-Host "Pipe server started (PID=$($serverProc.Id)). Waiting $ServerStartupDelaySec seconds for initialization..."
Start-Sleep -Seconds $ServerStartupDelaySec

if ($NoLaunchGame) {
    Write-Host "NoLaunchGame specified - not launching the game. Server running (PID=$($serverProc.Id))."
    Write-Host "Logs and transferred files will be saved to: $SaveDir"
    return
}

# Launch the game
if (-not (Test-Path -Path $GamePath)) {
    Write-Error "Game executable not found: $GamePath"
    Write-Host "Pipe server is still running (PID=$($serverProc.Id))."
    exit 1
}

$gameWorkDir = Split-Path -Path $GamePath -Parent
Write-Host "Launching game: $GamePath (WorkingDirectory=$gameWorkDir)"
Start-Process -FilePath $GamePath -WorkingDirectory $gameWorkDir

Write-Host "Done. Pipe server PID=$($serverProc.Id). Logs and transferred files: $SaveDir"

# Auto-open tail window unless disabled
if (-not $NoTailWindow) {
    $tailScript = Join-Path $PSScriptRoot "tail_ipc_files.ps1"
    if (Test-Path $tailScript) {
        Write-Host "Opening log tail window..."
        Start-Process -FilePath 'pwsh' -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$tailScript`" -SaveDir `"$SaveDir`" -NewWindow" -WindowStyle Normal
    }
}

Write-Host ""
Write-Host "=== Quick Reference ==="
Write-Host "Server PID: $($serverProc.Id)"
Write-Host "Logs/files: $SaveDir"
Write-Host "Stop server: Stop-Process -Id $($serverProc.Id)"
