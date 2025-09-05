$paths = @(
    'C:\Users\brend\Documents\GitHub\Injector\temp\x4_injector.log',
    Join-Path $env:TEMP 'X4_IPC_Logs\x4_injector.log'
)

# Print header and last 200 lines
$counts = @{}
foreach ($p in $paths) {
    Write-Host '---' $p '---'
    if (Test-Path $p) {
        $fi = Get-Item $p
        Write-Host "FullName: $($fi.FullName)  Length: $($fi.Length)  LastWriteTime: $($fi.LastWriteTime)"
        $lines = @()
        try { $lines = Get-Content -Path $p -ErrorAction Stop } catch { Write-Host "Failed to read $p : $_" }
        if ($lines.Count -gt 0) {
            Write-Host '--- Last 200 lines ---'
            $start = [Math]::Max(0, $lines.Count - 200)
            for ($i = $start; $i -lt $lines.Count; $i++) { Write-Host $lines[$i] }
        } else { Write-Host '(no lines)' }
        $counts[$p] = $lines.Count
    } else {
        Write-Host 'Not found'
        $counts[$p] = 0
    }
}

# Poll for changes for a short period
$durationSeconds = 6
$intervalSeconds = 1
Write-Host "Tailing for $durationSeconds seconds (poll every $intervalSeconds s)..."
for ($t = 0; $t -lt $durationSeconds; $t += $intervalSeconds) {
    Start-Sleep -Seconds $intervalSeconds
    foreach ($p in $paths) {
        if (!(Test-Path $p)) { continue }
        try {
            $lines = Get-Content -Path $p -ErrorAction Stop
        } catch { Write-Host "Failed to read $p : $_"; continue }
        $prev = $counts[$p]
        if ($lines.Count -gt $prev) {
            Write-Host "-- New lines in $p (+$($lines.Count - $prev)) --"
            for ($i = $prev; $i -lt $lines.Count; $i++) { Write-Host $lines[$i] }
            $counts[$p] = $lines.Count
        }
    }
}

Write-Host 'Done.'
