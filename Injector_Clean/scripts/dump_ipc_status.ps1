# dumps IPC log status and recent candidate files in %TEMP%
param(
    [int]$TailLines = 200
)

Write-Output "Looking for IPC logs in: $env:TEMP"
$log = Get-ChildItem -Path $env:TEMP -Filter 'x4_ipc_injector_*.log' -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending | Select-Object -First 1
if ($null -ne $log) {
    Write-Output "Found log: $($log.FullName) (LastWrite: $($log.LastWriteTime))"
    Write-Output "--- Last $TailLines lines ---"
    Get-Content $log.FullName -Tail $TailLines | ForEach-Object { Write-Output $_ }
    Write-Output "--- Searching log for transfer keywords ---"
    Select-String -Path $log.FullName -Pattern 'file','save','chunk','FILE_START','FILE_COMPLETE','filename' -SimpleMatch -CaseSensitive:$false | ForEach-Object { Write-Output $_.Line }
} else {
    Write-Output "No IPC logs found in $env:TEMP"
}

Write-Output "--- Recent candidate files in %TEMP% (xml, xml.gz, dat, lua) ---"
Get-ChildItem -Path $env:TEMP -Recurse -File -Include *.xml,*.xml.gz,*.dat,*.lua -ErrorAction SilentlyContinue | Where-Object { $_.LastWriteTime -gt (Get-Date).AddHours(-2) } | Sort-Object LastWriteTime -Descending | Select-Object FullName,Length,LastWriteTime -First 50 | ForEach-Object { Write-Output ("$($_.FullName) | $($_.Length) bytes | $($_.LastWriteTime)") }
