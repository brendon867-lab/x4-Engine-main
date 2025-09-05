#!/usr/bin/env pwsh
# Safe X4 Launch Script with Injector Support
# This script ensures all components are ready before launching X4

param(
    [switch]$SkipPythonServer,
    [switch]$DelayedHook,
    [int]$VulkanDelay = 8000,
    [switch]$Debug
)

Write-Host "=== X4 Foundations Safe Launch Script ===" -ForegroundColor Green

# Set environment variables for safer injection
$env:VULKAN_HOOK_DELAY_MS = $VulkanDelay
if ($Debug) {
    $env:X4_IPC_LOGGING = "1"
}

# Paths
$InjectorPath = "C:\Users\brend\Documents\GitHub\Injector"
$LuaExecutorPath = "$InjectorPath\build_root\LuaExecutor\Release\LuaExecutor.asi"
$PythonServerPath = "$InjectorPath\X4_Python_Pipe_Server"
$X4GamePath = "C:\Program Files (x86)\Steam\steamapps\common\X4 Foundations"
$X4Executable = "$X4GamePath\X4.exe"

Write-Host "Checking prerequisites..." -ForegroundColor Yellow

# Check if LuaExecutor.asi exists
if (-not (Test-Path $LuaExecutorPath)) {
    Write-Host "ERROR: LuaExecutor.asi not found at $LuaExecutorPath" -ForegroundColor Red
    Write-Host "Please build the project first using: cmake --build `"build_root\LuaExecutor`" --config Release --target LuaExecutor" -ForegroundColor Yellow
    exit 1
}

# Check if X4 executable exists
if (-not (Test-Path $X4Executable)) {
    Write-Host "ERROR: X4.exe not found at $X4Executable" -ForegroundColor Red
    Write-Host "Please check your X4 installation path" -ForegroundColor Yellow
    exit 1
}

# Copy LuaExecutor.asi to X4 directory
try {
    Write-Host "Copying LuaExecutor.asi to X4 directory..." -ForegroundColor Cyan
    Copy-Item $LuaExecutorPath "$X4GamePath\LuaExecutor.asi" -Force
    Write-Host "✓ LuaExecutor.asi copied successfully" -ForegroundColor Green
} catch {
    Write-Host "ERROR: Failed to copy LuaExecutor.asi: $($_.Exception.Message)" -ForegroundColor Red
    exit 1
}

# Start Python pipe server if not skipped
if (-not $SkipPythonServer) {
    Write-Host "Starting Python pipe server..." -ForegroundColor Cyan
    
    if (Test-Path "$PythonServerPath\main.py") {
        try {
            # Start Python server in background
            $pythonArgs = @("$PythonServerPath\main.py")
            $pythonProcess = Start-Process -FilePath "python" -ArgumentList $pythonArgs -WorkingDirectory $PythonServerPath -WindowStyle Minimized -PassThru
            Write-Host "✓ Python server started (PID: $($pythonProcess.Id))" -ForegroundColor Green
            
            # Give server time to start
            Start-Sleep -Seconds 3
            
            # Verify server is running
            if ($pythonProcess.HasExited) {
                Write-Host "WARNING: Python server process exited immediately" -ForegroundColor Yellow
            }
        } catch {
            Write-Host "WARNING: Failed to start Python server: $($_.Exception.Message)" -ForegroundColor Yellow
            Write-Host "Continuing without Python server..." -ForegroundColor Yellow
        }
    } else {
        Write-Host "WARNING: Python server not found at $PythonServerPath\main.py" -ForegroundColor Yellow
    }
}

# Clean up any previous X4 processes
Write-Host "Checking for existing X4 processes..." -ForegroundColor Cyan
$existingX4 = Get-Process -Name "X4" -ErrorAction SilentlyContinue
if ($existingX4) {
    Write-Host "WARNING: Existing X4 process found (PID: $($existingX4.Id))" -ForegroundColor Yellow
    Write-Host "Please close X4 before running this script" -ForegroundColor Yellow
    exit 1
}

# Create temp directory for logs
$tempDir = "$InjectorPath\temp"
if (-not (Test-Path $tempDir)) {
    New-Item -ItemType Directory -Path $tempDir -Force | Out-Null
}

Write-Host "Launching X4 Foundations with injector..." -ForegroundColor Green
Write-Host "Vulkan hook delay: $VulkanDelay ms" -ForegroundColor Cyan

try {
    # Launch X4
    $x4Process = Start-Process -FilePath $X4Executable -WorkingDirectory $X4GamePath -PassThru
    Write-Host "✓ X4 launched successfully (PID: $($x4Process.Id))" -ForegroundColor Green
    
    # Monitor the process for a bit
    Write-Host "Monitoring X4 startup..." -ForegroundColor Cyan
    $monitorTime = 0
    $maxMonitorTime = 30
    
    while ($monitorTime -lt $maxMonitorTime -and -not $x4Process.HasExited) {
        Start-Sleep -Seconds 1
        $monitorTime++
        
        if ($monitorTime -eq 10) {
            Write-Host "X4 has been running for 10 seconds - injection should be starting..." -ForegroundColor Cyan
        }
        
        if ($monitorTime -eq 20) {
            Write-Host "X4 has been running for 20 seconds - checking for stability..." -ForegroundColor Cyan
        }
    }
    
    if ($x4Process.HasExited) {
        Write-Host "ERROR: X4 process exited unexpectedly (Exit code: $($x4Process.ExitCode))" -ForegroundColor Red
        
        # Check for crash dumps or logs
        $crashFiles = Get-ChildItem -Path $X4GamePath -Filter "*.dmp" -ErrorAction SilentlyContinue
        if ($crashFiles) {
            Write-Host "Crash dumps found:" -ForegroundColor Yellow
            $crashFiles | ForEach-Object { Write-Host "  - $($_.Name)" }
        }
        
        exit 1
    } else {
        Write-Host "✓ X4 appears to be running stably" -ForegroundColor Green
        Write-Host "Check the X4 game console or logs for injection status" -ForegroundColor Cyan
        Write-Host "Logs are saved to: $tempDir" -ForegroundColor Cyan
    }
    
} catch {
    Write-Host "ERROR: Failed to launch X4: $($_.Exception.Message)" -ForegroundColor Red
    exit 1
}

Write-Host "Launch script completed successfully!" -ForegroundColor Green
Write-Host "X4 PID: $($x4Process.Id)" -ForegroundColor Cyan

# Optionally wait for user input
if ($Debug) {
    Write-Host "Press any key to exit..." -ForegroundColor Yellow
    $null = $Host.UI.RawUI.ReadKey("NoEcho,IncludeKeyDown")
}