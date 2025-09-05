# Test the improved memory scanner with basic EngineCore integration
# This script tests the fix for corrupted string data

Write-Host "Testing Memory Scanner Fix with Basic EngineCore Integration"
Write-Host "================================================================"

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

Write-Host "`nStarting memory scanner test..."

# Trigger a filtered scan (safest option)
Write-Host "Triggering filtered scan..."
"test" | Out-File -FilePath "C:\Users\brend\Documents\GitHub\Injector\temp\filtered_scan.txt" -Encoding ASCII

# Monitor for 30 seconds
Write-Host "Monitoring for 30 seconds..."
$startTime = Get-Date
$endTime = $startTime.AddSeconds(30)

$engineLogPath = "C:\Users\brend\Documents\GitHub\Injector\temp\engine_core.log"
$extractorLogPath = "C:\Users\brend\Documents\GitHub\Injector\temp\game_data_extractor.log"

while ((Get-Date) -lt $endTime) {
    # Check if game is still running
    $currentGameProcess = Get-Process -Name "X4" -ErrorAction SilentlyContinue
    if (-not $currentGameProcess) {
        Write-Host "❌ GAME CRASHED! Test failed." -ForegroundColor Red
        exit 1
    }
    
    # Check for recent engine activity
    if (Test-Path $engineLogPath) {
        $engineLines = Get-Content $engineLogPath -Tail 5 -ErrorAction SilentlyContinue
        if ($engineLines) {
            $recentEngine = $engineLines | Where-Object { $_ -match (Get-Date).ToString("yyyy-MM-dd") }
            if ($recentEngine) {
                Write-Host "✅ EngineCore activity detected" -ForegroundColor Green
                break
            }
        }
    }
    
    # Check for extractor activity
    if (Test-Path $extractorLogPath) {
        $extractorLines = Get-Content $extractorLogPath -Tail 5 -ErrorAction SilentlyContinue
        if ($extractorLines) {
            $recentExtractor = $extractorLines | Where-Object { $_ -match (Get-Date).ToString("yyyy-MM-dd") }
            if ($recentExtractor) {
                Write-Host "✅ GameDataExtractor activity detected" -ForegroundColor Green
            }
        }
    }
    
    Write-Host "." -NoNewline
    Start-Sleep -Seconds 2
}

Write-Host "`n"

# Final status check
$finalGameProcess = Get-Process -Name "X4" -ErrorAction SilentlyContinue
if ($finalGameProcess) {
    Write-Host "✅ SUCCESS: Game remained stable during test!" -ForegroundColor Green
    
    # Check logs for successful operations
    if (Test-Path $engineLogPath) {
        $engineLines = Get-Content $engineLogPath -Tail 10 -ErrorAction SilentlyContinue
        $entityDetected = $engineLines | Where-Object { $_ -match "OnEntityDetected" }
        if ($entityDetected) {
            Write-Host "✅ OnEntityDetected callbacks working!" -ForegroundColor Green
            Write-Host "Recent EngineCore activity:"
            $entityDetected | Select-Object -Last 3 | ForEach-Object { Write-Host "  $_" -ForegroundColor Cyan }
        }
    }
    
    if (Test-Path $extractorLogPath) {
        $extractorLines = Get-Content $extractorLogPath -Tail 10 -ErrorAction SilentlyContinue
        $validStrings = $extractorLines | Where-Object { $_ -match "valid.*string" }
        if ($validStrings) {
            Write-Host "✅ String validation working!" -ForegroundColor Green
        }
    }
    
    Write-Host "`n🎉 Memory scanner fix appears to be working!" -ForegroundColor Green
    Write-Host "You can now consider re-enabling more EngineCore features." -ForegroundColor Yellow
} else {
    Write-Host "❌ FAILURE: Game crashed during test!" -ForegroundColor Red
    exit 1
}

# Clean up trigger file
if (Test-Path "C:\Users\brend\Documents\GitHub\Injector\temp\filtered_scan.txt") {
    Remove-Item "C:\Users\brend\Documents\GitHub\Injector\temp\filtered_scan.txt" -Force
}

Write-Host "`nTest completed successfully!" -ForegroundColor Green