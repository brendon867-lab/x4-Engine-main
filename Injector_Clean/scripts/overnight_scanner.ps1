param(
    [switch]$Enable,
    [switch]$Disable,
    [switch]$Status
)

$markerFile = "C:\Users\brend\Documents\GitHub\Injector\temp\overnight_scan.txt"

if ($Enable) {
    if (-not (Test-Path $markerFile)) {
        $content = @"
Overnight scan marker file - presence of this file triggers low-impact overnight scanning.
Delete this file to disable overnight scanning on next injector startup.
Created: $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')
"@
        Set-Content -Path $markerFile -Value $content
        Write-Host "✅ Overnight scanner ENABLED. Will start on next game launch."
        Write-Host "   The scanner will run very gently, scanning only 5 files every 10 seconds."
        Write-Host "   Memory scans occur every 10 minutes to minimize performance impact."
    } else {
        Write-Host "✅ Overnight scanner is already enabled."
    }
}
elseif ($Disable) {
    if (Test-Path $markerFile) {
        Remove-Item -Path $markerFile -Force
        Write-Host "🛑 Overnight scanner DISABLED. Will stop after current game session ends."
    } else {
        Write-Host "🛑 Overnight scanner is already disabled."
    }
}
elseif ($Status) {
    if (Test-Path $markerFile) {
        Write-Host "✅ Overnight scanner is ENABLED"
        Write-Host "   Marker file: $markerFile"
        Write-Host "   Created: $(Get-Item $markerFile | Select-Object -ExpandProperty CreationTime)"
    } else {
        Write-Host "🛑 Overnight scanner is DISABLED"
        Write-Host "   No marker file found at: $markerFile"
    }
}
else {
    Write-Host "Overnight Scanner Control"
    Write-Host "========================="
    Write-Host ""
    Write-Host "Usage:"
    Write-Host "  .\overnight_scanner.ps1 -Enable    # Enable overnight scanning"
    Write-Host "  .\overnight_scanner.ps1 -Disable   # Disable overnight scanning"
    Write-Host "  .\overnight_scanner.ps1 -Status    # Check current status"
    Write-Host ""
    Write-Host "Current Status:"
    if (Test-Path $markerFile) {
        Write-Host "  ✅ ENABLED - Low-impact scanning will run overnight"
    } else {
        Write-Host "  🛑 DISABLED - No overnight scanning"
    }
    Write-Host ""
    Write-Host "About Overnight Scanner:"
    Write-Host "  • Very low impact: 5 files every 10 seconds"
    Write-Host "  • Memory scans every 10 minutes only"
    Write-Host "  • Skips files larger than 100MB"
    Write-Host "  • Perfect for running overnight without affecting performance"
    Write-Host "  • Stops automatically when game exits"
}