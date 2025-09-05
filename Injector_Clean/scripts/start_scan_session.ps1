#
# Starts a full AI scan session by launching the required components in order.
# 1. Stops any previous instances of the engine or game.
# 2. Starts the C++ AI engine (pipe server).
# 3. Starts the game, which will connect to the engine via the injected ASI.
#

# --- Configuration ---
$GamePath = "C:\Program Files (x86)\Steam\steamapps\common\X4 Foundations"
$EnginePath = "C:\Users\brend\Documents\GitHub\Injector\phase1\build\vs2022\bin\Release\pipe_server_cpp.exe"
$GameExecutable = Join-Path $GamePath "X4.exe"

# --- Main Script ---

Write-Host "🚀 Starting AI Scan Session..." -ForegroundColor Cyan

# 1. Stop existing processes to ensure a clean slate
Write-Host "   - Stopping existing processes (X4.exe, pipe_server_cpp.exe)..."
Get-Process -Name "X4", "pipe_server_cpp" -ErrorAction SilentlyContinue | Stop-Process -Force
Write-Host "   - Done."

# 2. Start the AI Engine (Pipe Server)
if (-not (Test-Path $EnginePath)) {
    Write-Host "❌ Engine executable not found at: $EnginePath" -ForegroundColor Red
    Write-Host "   Please build the 'pipe_server_cpp' target first." -ForegroundColor Red
    exit 1
}

Write-Host "   - Starting AI Engine (pipe_server_cpp.exe)..."
Start-Process -FilePath $EnginePath -WorkingDirectory (Split-Path $EnginePath)
Write-Host "   - Engine started. Waiting for it to initialize..."
Start-Sleep -Seconds 5

# 3. Start the Game
if (-not (Test-Path $GameExecutable)) {
    Write-Host "❌ Game executable not found at: $GameExecutable" -ForegroundColor Red
    Write-Host "   Please check the -GamePath parameter." -ForegroundColor Red
    exit 1
}

Write-Host "   - Starting X4 Foundations..."
Start-Process -FilePath $GameExecutable -WorkingDirectory $GamePath
Write-Host "   - Game launched."

Write-Host "✅ Scan session started successfully!" -ForegroundColor Green
Write-Host "   - AI Engine is running in a separate window."
Write-Host "   - X4 is starting up."
Write-Host "   - The LuaExecutor.asi will now attempt to connect to the engine."
