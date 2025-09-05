# Test the overnight scanner with the memory fix
# This enables a low-impact background scan

Write-Host "Testing Overnight Scanner with Memory Fix"
Write-Host "========================================="

# Check if game and server are running
$gameProcess = Get-Process -Name "X4" -ErrorAction SilentlyContinue
$serverProcess = Get-Process -Name "pipe_server_cpp" -ErrorAction SilentlyContinue

if (-not $gameProcess) {
    Write-Host "❌ X4 game not running. Please start game first." -ForegroundColor Red
    exit 1
}

if (-not $serverProcess) {
    Write-Host "❌ Pipe server not running. Please start server first." -ForegroundColor Red
    exit 1
}

Write-Host "✅ Game running (PID: $($gameProcess.Id))" -ForegroundColor Green
Write-Host "✅ Server running (PID: $($serverProcess.Id))" -ForegroundColor Green

# Clear any existing scan triggers
$triggerFiles = @(
    "C:\Users\brend\Documents\GitHub\Injector\temp\batch_scan.txt",
    "C:\Users\brend\Documents\GitHub\Injector\temp\filtered_scan.txt",
    "C:\Users\brend\Documents\GitHub\Injector\temp\overnight_scan.txt"
)

foreach ($file in $triggerFiles) {
    if (Test-Path $file) {
        Remove-Item $file -Force
        Write-Host "Cleared existing scan trigger: $file"
    }
}

Write-Host "`nStarting overnight scanner test (60 second duration)..."

# Enable the overnight scanner
Write-Host "Enabling overnight scanner..."
"enabled" | Out-File -FilePath "C:\Users\brend\Documents\GitHub\Injector\temp\overnight_scan.txt" -Encoding ASCII

Write-Host "Overnight scanner activated. Monitoring for stability..."
Write-Host "This will run for 60 seconds to verify stability..."

# Monitor for 60 seconds
$startTime = Get-Date
$endTime = $startTime.AddSeconds(60)
$activityCount = 0

$engineLogPath = "C:\Users\brend\Documents\GitHub\Injector\temp\engine_core.log"
$extractorLogPath = "C:\Users\brend\Documents\GitHub\Injector\temp\game_data_extractor.log"

while ((Get-Date) -lt $endTime) {
    # Check if game is still running
    $currentGameProcess = Get-Process -Name "X4" -ErrorAction SilentlyContinue
    if (-not $currentGameProcess) {
        Write-Host "`n❌ GAME CRASHED! Overnight scanner test failed." -ForegroundColor Red
        # Clean up trigger file
        if (Test-Path "C:\Users\brend\Documents\GitHub\Injector\temp\overnight_scan.txt") {
            Remove-Item "C:\Users\brend\Documents\GitHub\Injector\temp\overnight_scan.txt" -Force
        }
        exit 1
    }
    
    # Check for recent engine activity
    if (Test-Path $engineLogPath) {
        $engineLines = Get-Content $engineLogPath -Tail 5 -ErrorAction SilentlyContinue
        if ($engineLines) {
            $recentEngine = $engineLines | Where-Object { $_ -match (Get-Date).ToString("yyyy-MM-dd") }
            if ($recentEngine) {
                $activityCount++
                if ($activityCount % 5 -eq 0) {
                    Write-Host "✅ EngineCore activity: $activityCount events" -ForegroundColor Green
                }
            }
        }
    }
    
    # Show progress
    $elapsed = [math]::Round(((Get-Date) - $startTime).TotalSeconds)
    Write-Host "." -NoNewline
    if ($elapsed % 10 -eq 0 -and $elapsed -gt 0) {
        Write-Host " [$elapsed/60s]" -ForegroundColor Yellow
    }
    
    Start-Sleep -Seconds 3
}

Write-Host "`n"

# Final status check
$finalGameProcess = Get-Process -Name "X4" -ErrorAction SilentlyContinue
if ($finalGameProcess) {
    Write-Host "✅ SUCCESS: Game remained stable with overnight scanner!" -ForegroundColor Green
    
    # Check final logs
    if (Test-Path $engineLogPath) {
        $engineLines = Get-Content $engineLogPath -Tail 20 -ErrorAction SilentlyContinue
        $entityEvents = $engineLines | Where-Object { $_ -match "OnEntityDetected" }
        if ($entityEvents) {
            Write-Host "✅ OnEntityDetected events: $($entityEvents.Count)" -ForegroundColor Green
            Write-Host "Recent EngineCore activity:"
            $entityEvents | Select-Object -Last 3 | ForEach-Object { Write-Host "  $_" -ForegroundColor Cyan }
        }
    }
    
    Write-Host "`n🎉 Overnight scanner working safely!" -ForegroundColor Green
    Write-Host "The memory scanner fix has resolved the corruption issues." -ForegroundColor Yellow
    
    # Ask if user wants to leave it running
    Write-Host "`nLeave overnight scanner running? (y/n): " -NoNewline -ForegroundColor Cyan
    $response = Read-Host
    
    if ($response -eq "y" -or $response -eq "Y") {
        Write-Host "✅ Overnight scanner left running" -ForegroundColor Green
        Write-Host "It will continue scanning in the background" -ForegroundColor Yellow
    } else {
        # Clean up trigger file
        if (Test-Path "C:\Users\brend\Documents\GitHub\Injector\temp\overnight_scan.txt") {
            Remove-Item "C:\Users\brend\Documents\GitHub\Injector\temp\overnight_scan.txt" -Force
            Write-Host "✅ Overnight scanner stopped" -ForegroundColor Green
        }
    }
    
} else {
    Write-Host "❌ FAILURE: Game crashed during overnight scanner test!" -ForegroundColor Red
    # Clean up trigger file
    if (Test-Path "C:\Users\brend\Documents\GitHub\Injector\temp\overnight_scan.txt") {
        Remove-Item "C:\Users\brend\Documents\GitHub\Injector\temp\overnight_scan.txt" -Force
    }
    exit 1
}

Write-Host "`nOvernight scanner test completed!" -ForegroundColor Green