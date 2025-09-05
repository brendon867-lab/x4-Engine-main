param(
    [string]$EngineExe = '',
    [string]$ExternExe = '',
    [string]$EngineArgs = '--live',
    [string]$ExternArgs = '',
    [string]$PipeName = 'X4_AI_Pipe',
    [string]$LogsDir = '',
    [int]$WaitTimeoutSec = 30
)

# Determine repo root (script directory if available, otherwise current location)
$RepoRoot = if ($PSScriptRoot) { $PSScriptRoot } else { (Get-Location).Path }

if ([string]::IsNullOrWhiteSpace($LogsDir)) { $LogsDir = Join-Path $RepoRoot 'logs' }
if (-not (Test-Path $LogsDir)) { New-Item -Path $LogsDir -ItemType Directory | Out-Null }

$engineLog = Join-Path $LogsDir 'engine.log'
$engineErr = Join-Path $LogsDir 'engine.err'
$externLog = Join-Path $LogsDir 'extern.log'
$externErr = Join-Path $LogsDir 'extern.err'

Write-Host "Repo root: $RepoRoot"
Write-Host "Waiting for pipe: \\.\\pipe\\$PipeName"

# Resolve EngineExe if not provided
if ([string]::IsNullOrWhiteSpace($EngineExe)) {
    $cfgPath = Join-Path $RepoRoot 'Workspace_python\config.json'
    if (Test-Path $cfgPath) {
        try { $cfg = Get-Content $cfgPath -Raw | ConvertFrom-Json } catch { $cfg = $null }
        if ($cfg -and $cfg.packaged_backend -and $cfg.packaged_backend.path) { $EngineExe = $cfg.packaged_backend.path }
    }

    $candidates = @(
        Join-Path $RepoRoot 'Phase2\engine\build_release\Release\engine.exe',
        Join-Path $RepoRoot 'build_release\Release\engine.exe',
        Join-Path $RepoRoot 'Test_engine\engine.exe',
        Join-Path $RepoRoot 'Phase2\build_release\Release\engine.exe'
    )
    foreach ($c in $candidates) { if (Test-Path $c) { $EngineExe = $c; break } }
}

if (-not (Test-Path $EngineExe)) {
    Write-Warning "Engine not found at '$EngineExe'. Pass -EngineExe <path> to override."
    exit 2
}

Write-Host "Starting engine: $EngineExe $EngineArgs"
$engineWorkDir = Split-Path -Path $EngineExe -Parent
$engineProc = Start-Process -FilePath $EngineExe -ArgumentList $EngineArgs -WorkingDirectory $engineWorkDir -RedirectStandardOutput $engineLog -RedirectStandardError $engineErr -PassThru
Write-Host "Engine pid=$($engineProc.Id)"

# Wait for named pipe to appear (or until timeout / engine exit)
$pipePath = "\\.\pipe\$PipeName"
$startTime = Get-Date
$timeoutAt = $startTime.AddSeconds($WaitTimeoutSec)
$pipeFound = $false
while ((Get-Date) -lt $timeoutAt) {
    if (Test-Path $pipePath) { $pipeFound = $true; Write-Host "Pipe found: $pipePath"; break }
    if ($engineProc.HasExited) { Write-Error "Engine exited (code $($engineProc.ExitCode)). See $engineErr"; break }
    Start-Sleep -Milliseconds 200
}

if (-not $pipeFound) { Write-Warning "Named pipe did not appear within $WaitTimeoutSec seconds." }

# Start extern brain (exe preferred, otherwise fallback to Workspace_python/main.py)
if ([string]::IsNullOrWhiteSpace($ExternExe) -or -not (Test-Path $ExternExe)) {
    $candidates = @(
        Join-Path $RepoRoot 'x4externalbrain.exe',
        Join-Path $RepoRoot 'Workspace_python\x4externalbrain.exe'
    )
    foreach ($c in $candidates) { if (Test-Path $c) { $ExternExe = $c; break } }
}

if (Test-Path $ExternExe) {
    Write-Host "Starting extern: $ExternExe $ExternArgs"
    $externWorkDir = Split-Path -Path $ExternExe -Parent
    $externProc = Start-Process -FilePath $ExternExe -ArgumentList $ExternArgs -WorkingDirectory $externWorkDir -RedirectStandardOutput $externLog -RedirectStandardError $externErr -PassThru
    Write-Host "Extern pid=$($externProc.Id)"
}
else {
    $pyDir = Join-Path $RepoRoot 'Workspace_python'
    $pyMain = Join-Path $pyDir 'main.py'
    if (Test-Path $pyMain) {
        Write-Host 'Starting Python server fallback (python -m main)'
        $externProc = Start-Process -FilePath 'python' -ArgumentList '-m', 'main' -WorkingDirectory $pyDir -RedirectStandardOutput $externLog -RedirectStandardError $externErr -PassThru
        Write-Host "Python server pid=$($externProc.Id)"
    }
    else {
        Write-Warning 'No extern exe and no Workspace_python/main.py found; not starting extern brain.'
    }
}

Write-Host ''
Write-Host "Engine log: $engineLog"
Write-Host "Engine err: $engineErr"
Write-Host "Extern log: $externLog"
Write-Host "Extern err: $externErr"
Write-Host ''
Write-Host "Tail logs with (separate consoles):"
Write-Host "pwsh -NoProfile -Command \"Get-Content -Path '$engineLog' -Tail 50 -Wait\""
Write-Host "pwsh -NoProfile -Command \"Get-Content -Path '$externLog' -Tail 50 -Wait\""

if ($engineProc) { Get-Process -Id $engineProc.Id -ErrorAction SilentlyContinue | Select-Object Id, ProcessName, StartTime }
if ($externProc) { Get-Process -Id $externProc.Id -ErrorAction SilentlyContinue | Select-Object Id, ProcessName, StartTime }

Write-Host 'Done.'