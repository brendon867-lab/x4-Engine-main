# Schedule ASI replacement on next reboot using MoveFileEx
param(
    [string]$GamePath = "C:\Program Files (x86)\Steam\steamapps\common\X4 Foundations"
)

Write-Host "=== Scheduling HUB Scanner Replacement on Reboot ===" -ForegroundColor Cyan

$buildPath = "C:\Users\brend\Documents\GitHub\Injector\X4_LuaExecutor-main\build\Release\LuaExecutor.asi"
$targetPath = Join-Path $GamePath "LuaExecutor.asi"

# Verify paths
if (-not (Test-Path $buildPath)) {
    Write-Host "❌ Build file not found: $buildPath" -ForegroundColor Red
    exit 1
}

if (-not (Test-Path $GamePath)) {
    Write-Host "❌ Game directory not found: $GamePath" -ForegroundColor Red
    exit 1
}

Write-Host "✅ Build file: $buildPath" -ForegroundColor Green
Write-Host "✅ Target file: $targetPath" -ForegroundColor Green

# Add Win32 API for MoveFileEx
Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;

public static class Win32FileApi {
    [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
    public static extern bool MoveFileEx(string lpExistingFileName, string lpNewFileName, int dwFlags);
}
"@

# Flags: MOVEFILE_REPLACE_EXISTING (0x1) | MOVEFILE_DELAY_UNTIL_REBOOT (0x4) => 0x5
$flags = 0x5

Write-Host "🔄 Scheduling file replacement on next reboot..." -ForegroundColor Yellow

try {
    $result = [Win32FileApi]::MoveFileEx($buildPath, $targetPath, $flags)
    
    if ($result) {
        Write-Host "✅ Successfully scheduled ASI replacement on next reboot!" -ForegroundColor Green
        Write-Host "" -ForegroundColor White
        Write-Host "📋 What happens next:" -ForegroundColor Cyan
        Write-Host "   1. Reboot your computer" -ForegroundColor White
        Write-Host "   2. Windows will replace the locked ASI file during boot" -ForegroundColor White
        Write-Host "   3. Launch X4 after reboot to test the ultra-safe scanner" -ForegroundColor White
        Write-Host "" -ForegroundColor White
        Write-Host "🎯 Expected after reboot:" -ForegroundColor Green
        Write-Host "   • No crashes (ultra-safe mode)" -ForegroundColor White
        Write-Host "   • Console messages showing scanner initialization" -ForegroundColor White
        Write-Host "   • Scanner starts disabled for maximum safety" -ForegroundColor White
        Write-Host "" -ForegroundColor White
        Write-Host "⚠️  IMPORTANT: Reboot required for changes to take effect!" -ForegroundColor Yellow
    }
    else {
        $err = [System.ComponentModel.Win32Exception]::new([Runtime.InteropServices.Marshal]::GetLastWin32Error())
        Write-Host "❌ Failed to schedule file replacement: $err" -ForegroundColor Red
        exit 1
    }
}
catch {
    Write-Host "❌ Exception occurred: $($_.Exception.Message)" -ForegroundColor Red
    exit 1
}

Write-Host "" -ForegroundColor White
Write-Host "=== Scheduled for Reboot ===" -ForegroundColor Cyan