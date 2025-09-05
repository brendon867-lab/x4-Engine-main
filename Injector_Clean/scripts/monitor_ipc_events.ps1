# Monitor filtered IPC events in real-time
param(
    [int]$TailLines = 5,
    [int]$RefreshSeconds = 2
)

$FilteredLogPath = "C:\Users\brend\Documents\GitHub\Injector\temp\json\filtered_ipc_events.jsonl"
$SummaryPath = "C:\Users\brend\Documents\GitHub\Injector\temp\json\ipc_summary.txt"

Write-Host "IPC Event Monitor" -ForegroundColor Cyan
Write-Host "=================" -ForegroundColor Cyan
Write-Host "Filtered log: $FilteredLogPath"
Write-Host "Summary: $SummaryPath"
Write-Host "Refresh interval: $RefreshSeconds seconds"
Write-Host "Showing last $TailLines events"
Write-Host ""

$LastEventCount = 0

while ($true) {
    Clear-Host
    Write-Host "IPC Event Monitor - $(Get-Date -Format 'HH:mm:ss')" -ForegroundColor Cyan
    Write-Host "=" * 50 -ForegroundColor Cyan
    
    # Show summary if available
    if (Test-Path $SummaryPath) {
        Write-Host "`nSummary:" -ForegroundColor Yellow
        Get-Content $SummaryPath | Select-Object -Last 10 | ForEach-Object {
            Write-Host $_ -ForegroundColor Gray
        }
    }
    
    # Show recent events
    if (Test-Path $FilteredLogPath) {
        $Events = Get-Content $FilteredLogPath -ErrorAction SilentlyContinue
        $CurrentEventCount = $Events.Count
        
        if ($CurrentEventCount -gt 0) {
            Write-Host "`nRecent Events (last $TailLines):" -ForegroundColor Yellow
            Write-Host ("-" * 50) -ForegroundColor Gray
            
            $Events | Select-Object -Last $TailLines | ForEach-Object {
                try {
                    $EventData = $_ | ConvertFrom-Json
                    $Color = switch -Wildcard ($EventData.event_type) {
                        "*ERROR*" { "Red" }
                        "*ENGINE*" { "Green" }
                        "*SCAN*" { "Cyan" }
                        "*MEMORY*" { "Yellow" }
                        "*handshake*" { "Magenta" }
                        "*connection*" { "Blue" }
                        default { "White" }
                    }
                    Write-Host "$($EventData.timestamp) [$($EventData.event_type)] $($EventData.message)" -ForegroundColor $Color
                } catch {
                    Write-Host $_ -ForegroundColor Gray
                }
            }
            
            if ($CurrentEventCount -ne $LastEventCount) {
                Write-Host "`n[NEW EVENTS: $($CurrentEventCount - $LastEventCount)]" -ForegroundColor Green
                $LastEventCount = $CurrentEventCount
            }
        } else {
            Write-Host "`nNo events yet..." -ForegroundColor Yellow
        }
    } else {
        Write-Host "`nWaiting for log file..." -ForegroundColor Yellow
    }
    
    Write-Host "`nPress Ctrl+C to stop monitoring" -ForegroundColor Gray
    Start-Sleep -Seconds $RefreshSeconds
}