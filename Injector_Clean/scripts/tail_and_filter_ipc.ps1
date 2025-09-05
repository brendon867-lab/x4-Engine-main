# Tail IPC logs and filter for relevant data
param(
    [string]$LogPath = "C:\Users\brend\Documents\GitHub\Injector\temp\ipc_logs\x4_ipc.log",
    [string]$OutputDir = "C:\Users\brend\Documents\GitHub\Injector\temp\json",
    [switch]$ShowAll = $false,
    [string[]]$FilterTypes = @("ENGINE", "SCAN", "MEMORY", "ERROR", "handshake", "connection")
)

# Ensure output directory exists
if (-not (Test-Path $OutputDir)) {
    New-Item -ItemType Directory -Path $OutputDir -Force | Out-Null
}

$FilteredLogPath = Join-Path $OutputDir "filtered_ipc_events.jsonl"
$SummaryPath = Join-Path $OutputDir "ipc_summary.txt"

Write-Host "Starting IPC log tail and filter..."
Write-Host "Log source: $LogPath"
Write-Host "Filtered output: $FilteredLogPath"
Write-Host "Summary: $SummaryPath"
Write-Host "Filter types: $($FilterTypes -join ', ')"
Write-Host "Press Ctrl+C to stop"
Write-Host ""

# Initialize counters
$EventCounts = @{}
$LastSummaryUpdate = Get-Date
$SummaryIntervalSeconds = 10

# Function to parse and filter log lines
function Parse-LogLine {
    param([string]$Line)
    
    if ([string]::IsNullOrWhiteSpace($Line)) { return }
    
    # Parse timestamp and event type
    if ($Line -match '^\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}\.\d{3} \[([^\]]+)\] (.+)$') {
        $EventType = $Matches[1]
        $Message = $Matches[2]
        
        # Check if this event type should be filtered
        $ShouldInclude = $ShowAll -or ($FilterTypes | Where-Object { $EventType -like "*$_*" })
        
        if ($ShouldInclude) {
            # Create structured event
            $LogEvent = @{
                timestamp = $Line.Substring(0, 23)
                event_type = $EventType
                message = $Message
                raw_line = $Line
            } | ConvertTo-Json -Compress
            
            # Write to filtered log
            Add-Content -Path $FilteredLogPath -Value $LogEvent
            
            # Display to console with color coding
            $Color = switch -Wildcard ($EventType) {
                "*ERROR*" { "Red" }
                "*ENGINE*" { "Green" }
                "*SCAN*" { "Cyan" }
                "*MEMORY*" { "Yellow" }
                "*handshake*" { "Magenta" }
                "*connection*" { "Blue" }
                default { "White" }
            }
            
            Write-Host "[$EventType] $Message" -ForegroundColor $Color
            
            # Update counters
            if (-not $EventCounts.ContainsKey($EventType)) {
                $EventCounts[$EventType] = 0
            }
            $EventCounts[$EventType]++
        }
    }
}

# Function to update summary
function Update-Summary {
    $Summary = @"
IPC Log Summary - $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')
================================================================

Event Counts:
$($EventCounts.GetEnumerator() | Sort-Object Name | ForEach-Object { "  $($_.Key): $($_.Value)" } | Out-String)

Total Events: $($EventCounts.Values | Measure-Object -Sum | Select-Object -ExpandProperty Sum)

Filter Settings:
  Show All: $ShowAll
  Filter Types: $($FilterTypes -join ', ')
  
Output Files:
  Filtered Events: $FilteredLogPath
  Summary: $SummaryPath
"@
    
    Set-Content -Path $SummaryPath -Value $Summary
}

# Wait for log file to exist
while (-not (Test-Path $LogPath)) {
    Write-Host "Waiting for log file to be created: $LogPath" -ForegroundColor Yellow
    Start-Sleep -Seconds 2
}

Write-Host "Log file found! Starting tail..." -ForegroundColor Green

# Start tailing and processing
try {
    # Use Get-Content with -Wait and -Tail
    Get-Content -Path $LogPath -Wait -Tail 0 | ForEach-Object {
        Parse-LogLine $_
        
        # Update summary periodically
        $Now = Get-Date
        if (($Now - $LastSummaryUpdate).TotalSeconds -ge $SummaryIntervalSeconds) {
            Update-Summary
            $LastSummaryUpdate = $Now
        }
    }
} catch {
    Write-Host "Error during log processing: $_" -ForegroundColor Red
} finally {
    # Final summary update
    Update-Summary
    Write-Host "Log tail stopped. Final summary written to: $SummaryPath" -ForegroundColor Yellow
}