# Diagnostic script to inspect IPC runtime state
Write-Host '--- Processes (matching keywords) ---'
Get-Process | Where-Object { $_.Name -match '(?i)x4|lua|pipe|ipc|injector|LuaExecutor' } | Select-Object Id,Name,StartTime -First 100 | Format-Table -AutoSize

Write-Host "`n--- Named pipes (root) ---"
try {
    Get-ChildItem -Path '\\.\\pipe\\' -ErrorAction Stop | Select-Object -First 200 | Format-Table Name -AutoSize
} catch { Write-Host 'Failed to enumerate pipes:' $_ }

Write-Host "`n--- Check specific pipe X4_AI_Pipe ---"
if (Test-Path '\\.\\pipe\\X4_AI_Pipe') { Write-Host 'Pipe \\.\\pipe\\X4_AI_Pipe exists' } else { Write-Host 'Pipe \\.\\pipe\\X4_AI_Pipe NOT found' }

Write-Host "`n--- IPC log dir contents ---"
$logDir = 'C:\temp\X4_IPC_Logs'
if (Test-Path $logDir) { Get-ChildItem -Path $logDir -File | Sort-Object LastWriteTime -Descending | Format-Table Name,Length,LastWriteTime -AutoSize } else { Write-Host "$logDir not found" }

Write-Host "`n--- Recent injector log (last 200 lines) ---"
$injLog = Join-Path $logDir 'x4_injector.log'
if (Test-Path $injLog) { Get-Content -Path $injLog -Tail 200 | ForEach-Object { Write-Host $_ } } else { Write-Host 'Injector log not found' }

Write-Host "`n--- Environment variables relevant to IPC ---"
$vars = 'X4_IPC_LOGGING','X4_IPC_SAVE_DIR','X4_IPC_SAVE_PREFIX','X4_IPC_DISABLE_SCANS'
foreach ($v in $vars) { Write-Host "$v = $([Environment]::GetEnvironmentVariable($v) -replace '\r|\n','')" }

Write-Host "`n--- Search for server/test binaries in repo (pipe_server, pipe_client, pipe_server_cpp, pipe_client_test) ---"
$repo = 'C:\Users\brend\Documents\GitHub\Injector'
Get-ChildItem -Path $repo -Recurse -Filter '*pipe_server*.exe' -ErrorAction SilentlyContinue | Select-Object -First 20 | Format-Table FullName,Length,LastWriteTime -AutoSize
Get-ChildItem -Path $repo -Recurse -Filter '*pipe_client*.exe' -ErrorAction SilentlyContinue | Select-Object -First 20 | Format-Table FullName,Length,LastWriteTime -AutoSize

Write-Host "`n--- Quick grep for 'scan' handler in ipc code ---"
$matches = Select-String -Path (Join-Path $repo '*') -Pattern '"type"\s*:\s*"scan"' -SimpleMatch -ErrorAction SilentlyContinue
if ($matches) { $matches | Select-Object -First 20 | ForEach-Object { Write-Host $_.Filename ':' $_.Line } } else { Write-Host 'No explicit "type":"scan" patterns in repo' }

Write-Host "`nDone."