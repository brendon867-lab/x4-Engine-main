# produce_luaexecutor_asi.ps1 - Updated for correct X4_LuaExecutor-main location
param(
    [string]$RepoRoot = "C:\Users\brend\Documents\GitHub\Injector"
)

$srcDll = Join-Path $RepoRoot 'X4_LuaExecutor-main\x64\Release\LuaExecutor.dll'
$destAsi = Join-Path $RepoRoot 'X4_LuaExecutor-main\x64\Release\LuaExecutor.asi'

Write-Host "Checking for LuaExecutor.dll at: $srcDll"
if (Test-Path $srcDll) {
    Write-Host "Found DLL - creating .asi: $destAsi"
    Copy-Item -Path $srcDll -Destination $destAsi -Force
    Write-Host "LuaExecutor.asi created successfully with new filtered scan functions"
    
    # Also copy to phase1 for compatibility
    $phase1Dest = "C:\Users\brend\Documents\GitHub\Injector\phase1\LuaExecutor.asi"
    Copy-Item -Path $destAsi -Destination $phase1Dest -Force
    Write-Host "Also copied to phase1: $phase1Dest"
    
    exit 0
}
else {
    Write-Host "LuaExecutor.dll not found; cannot produce .asi. Build the LuaExecutor project first."
    Write-Host "Expected location: $srcDll"
    exit 1
}