# Test script to safely deploy the ultra-safe HUB scanner
param(
    [string]$GamePath = "C:\Program Files (x86)\Steam\steamapps\common\X4 Foundations",
    [switch]$Force
)

Write-Host "=== HUB Scanner Ultra-Safe Deployment Test ===" -ForegroundColor Cyan

# Step 1: Check if game is running
$x4Process = Get-Process -Name "X4" -ErrorAction SilentlyContinue
if ($x4Process) {
    Write-Host "❌ X4.exe is currently running (PID: $($x4Process.Id))" -ForegroundColor Red
    Write-Host "Please close X4 completely before deploying the updated ASI." -ForegroundColor Yellow
    if (-not $Force) {
        exit 1
    }
}

# Step 2: Verify build exists
$buildPath = "C:\Users\brend\Documents\GitHub\Injector\X4_LuaExecutor-main\build\Release\LuaExecutor.asi"
if (-not (Test-Path $buildPath)) {
    Write-Host "❌ Build file not found: $buildPath" -ForegroundColor Red
    exit 1
}

Write-Host "✅ Build file found: $buildPath" -ForegroundColor Green
$buildInfo = Get-Item $buildPath
Write-Host "   Size: $([math]::Round($buildInfo.Length / 1MB, 2)) MB" -ForegroundColor Gray
Write-Host "   Modified: $($buildInfo.LastWriteTime)" -ForegroundColor Gray

# Step 3: Check target directory
if (-not (Test-Path $GamePath)) {
    Write-Host "❌ Game directory not found: $GamePath" -ForegroundColor Red
    Write-Host "Please specify correct path with -GamePath parameter" -ForegroundColor Yellow
    exit 1
}

$targetPath = Join-Path $GamePath "LuaExecutor.asi"
Write-Host "✅ Target path: $targetPath" -ForegroundColor Green

# Step 4: Backup existing ASI if present
if (Test-Path $targetPath) {
    $backupPath = Join-Path $GamePath "LuaExecutor.asi.backup"
    try {
        Copy-Item $targetPath $backupPath -Force
        Write-Host "✅ Backed up existing ASI to: $backupPath" -ForegroundColor Green
    }
    catch {
        Write-Host "⚠️  Warning: Could not backup existing ASI: $($_.Exception.Message)" -ForegroundColor Yellow
    }
}

# Step 5: Copy new ASI
Write-Host "🚀 Deploying ultra-safe HUB scanner..." -ForegroundColor Cyan
try {
    Copy-Item $buildPath $targetPath -Force
    Write-Host "✅ Successfully deployed new LuaExecutor.asi" -ForegroundColor Green
    
    # Verify copy
    $newFile = Get-Item $targetPath
    Write-Host "   Deployed size: $([math]::Round($newFile.Length / 1MB, 2)) MB" -ForegroundColor Gray
    Write-Host "   Deployed time: $($newFile.LastWriteTime)" -ForegroundColor Gray
    
}
catch {
    Write-Host "❌ Failed to copy ASI: $($_.Exception.Message)" -ForegroundColor Red
    
    if ($_.Exception.Message -like "*user-mapped section*" -or $_.Exception.HResult -eq 0x800704C8) {
        Write-Host "" -ForegroundColor White
        Write-Host "🔧 The file is currently memory-mapped by another process." -ForegroundColor Yellow
        Write-Host "   Possible solutions:" -ForegroundColor Yellow
        Write-Host "   1. Make sure X4.exe is completely closed (check Task Manager)" -ForegroundColor White
        Write-Host "   2. Close Steam overlay/Discord overlay" -ForegroundColor White
        Write-Host "   3. Temporarily disable antivirus real-time scanning" -ForegroundColor White
        Write-Host "   4. Reboot if the file remains locked" -ForegroundColor White
        Write-Host "" -ForegroundColor White
        Write-Host "   Run this script with -Force to show additional diagnostics" -ForegroundColor White
    }
    exit 1
}

# Step 6: Final verification
Write-Host "" -ForegroundColor White
Write-Host "🎯 Deployment complete! Next steps:" -ForegroundColor Green
Write-Host "   1. Launch X4 Foundations" -ForegroundColor White
Write-Host "   2. Monitor console output for scanner messages" -ForegroundColor White
Write-Host "   3. Look for these safe initialization messages:" -ForegroundColor White
Write-Host "      • [HUB_SCANNER] Scanning .text section..." -ForegroundColor Gray
Write-Host "      • [HUB_SCANNER] Pattern found at: 0x..." -ForegroundColor Gray
Write-Host "      • [HUB_SCANNER] Hook installed successfully" -ForegroundColor Gray
Write-Host "      • [HubScanner] Configuration applied (scanner starts disabled)" -ForegroundColor Gray
Write-Host "" -ForegroundColor White
Write-Host "   Expected result: NO CRASHES (scanner starts in ultra-safe mode)" -ForegroundColor Green
Write-Host "" -ForegroundColor White
Write-Host "   If you see crashes, please capture the crash dump and console output." -ForegroundColor Yellow

Write-Host "" -ForegroundColor White
Write-Host "=== Deployment Successful ===" -ForegroundColor Cyan