$logDir = 'C:\temp\X4_IPC_Logs'
$injectorLog = Join-Path $logDir 'x4_injector.log'
$exportDir = 'C:\Users\brend\Documents\GitHub\Injector\temp'

Write-Host '--- Injector log file ---'
if (Test-Path $injectorLog) {
    Get-Item $injectorLog | Format-List Name,FullName,Length,LastWriteTime
    Write-Host '--- Last 500 lines ---'
    try { Get-Content -Path $injectorLog -Tail 500 | ForEach-Object { Write-Host $_ } } catch { Write-Host 'Failed reading injector log:' $_ }
} else { Write-Host "Injector log not found: $injectorLog" }

Write-Host '--- Logs in X4_IPC_Logs directory ---'
if (Test-Path $logDir) {
    Get-ChildItem -Path $logDir -File | Sort-Object LastWriteTime -Descending | Format-Table Name,Length,LastWriteTime -AutoSize
} else { Write-Host "Log dir not found: $logDir" }

Write-Host '--- Searching all logs for scan/transfer/export events ---'
$patterns = 'scan|"type"\s*:\s*"scan"|transfer|export|save|file_transfer|asset|scanned'
if (Test-Path $logDir) {
    $matchesFound = $false
    Get-ChildItem -Path $logDir -File | ForEach-Object {
        $f = $_.FullName
        $m = Select-String -Path $f -Pattern $patterns -AllMatches -SimpleMatch:$false -ErrorAction SilentlyContinue
        if ($m) {
            $matchesFound = $true
            Write-Host "Matches in $f"
            $m | Select-Object -First 20 | ForEach-Object { Write-Host $_.Line }
            Write-Host '----'
        }
    }
    if (-not $matchesFound) { Write-Host 'No scan/transfer/export matches found in logs.' }
}

Write-Host '--- Export directory contents (recent) ---'
if (Test-Path $exportDir) {
    Get-ChildItem -Path $exportDir -File -Recurse | Sort-Object LastWriteTime -Descending | Select-Object -First 50 | Format-Table FullName,Length,LastWriteTime -AutoSize
} else { Write-Host "Export dir not found: $exportDir" }

Write-Host '--- Searching export files for scan/transfer markers ---'
if (Test-Path $exportDir) {
    $matches = Get-ChildItem -Path $exportDir -File -Recurse | Select-String -Pattern $patterns -SimpleMatch:$false -ErrorAction SilentlyContinue
    if ($matches) {
        $matches | Select-Object -First 50 | ForEach-Object { Write-Host "$($_.Filename): $($_.Line)" }
    } else { Write-Host 'No matches found in export files.' }
}

Write-Host 'Done.'
