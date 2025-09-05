# Continuous NDJSON filter runner
# Watches a directory for new .ndjson or .ndjson.gz files and runs the filter_engine_index.py script on them.
# Usage: pwsh -NoProfile -ExecutionPolicy Bypass -File scripts\continuous_filter.ps1 [-InputDir path] [-PollSeconds 3] [-Fields "id,name,type,position,source_file,source_ts"] [-Dedupe id]

param(
    [string]$InputDir = "${PSScriptRoot}\..\temp",
    [int]$PollSeconds = 3,
    [string]$Fields = "id,name,type,position,source_file,source_ts",
    [string]$Dedupe = "id",
    [string]$StateFile = "${PSScriptRoot}\..\temp\processed_state.json",
    [string]$OutDir = "${PSScriptRoot}\..\temp\processed"
)

$ErrorActionPreference = 'Stop'

Write-Host "Continuous NDJSON filter"
Write-Host "InputDir: $InputDir"
Write-Host "OutDir: $OutDir"
Write-Host "PollSeconds: $PollSeconds"
Write-Host "Fields: $Fields"
Write-Host "Dedupe: $Dedupe"
Write-Host "StateFile: $StateFile"

if (-not (Test-Path $InputDir)) {
    Write-Host "Creating input dir: $InputDir"
    New-Item -ItemType Directory -Path $InputDir -Force | Out-Null
}
if (-not (Test-Path $OutDir)) {
    Write-Host "Creating out dir: $OutDir"
    New-Item -ItemType Directory -Path $OutDir -Force | Out-Null
}

# Load processed state
$state = @{}
if (Test-Path $StateFile) {
    try {
        $state = Get-Content $StateFile -Raw | ConvertFrom-Json
    } catch {
        Write-Warning "Failed to read state file, starting fresh: $StateFile"
        $state = @{}
    }
}

function Save-State {
    param($s)
    $s | ConvertTo-Json -Depth 5 | Set-Content -Path $StateFile -Encoding UTF8
}

Write-Host "Watching for new .ndjson and .ndjson.gz files in: $InputDir"

while ($true) {
    try {
        $files = Get-ChildItem -Path $InputDir -Filter "*.ndjson*" -File -ErrorAction SilentlyContinue | Sort-Object LastWriteTime
        foreach ($f in $files) {
            $full = $f.FullName
            # Use path + lastwrite as key
            $key = "$($f.FullName)`|$($f.LastWriteTimeUtc.Ticks)"
            if ($state.ContainsKey($key) -or $state.ContainsKey($f.FullName)) {
                continue
            }

            Write-Host "New file detected: $($f.Name)"
            $outname = "$($f.BaseName).filtered.ndjson.gz"
            $outpath = Join-Path $OutDir $outname

            # Build python command
            $py = "python"
            $script = Join-Path $PSScriptRoot "filter_engine_index.py"
            $pyArgs = @("--input", "$full", "--output", "$outpath", "--fields", $Fields)
            if ($Dedupe) { $pyArgs += @("--dedupe", $Dedupe) }

            Write-Host "Running filter: $script -> $outpath"
            $proc = Start-Process -FilePath $py -ArgumentList $pyArgs -NoNewWindow -Wait -PassThru
            if ($proc.ExitCode -eq 0) {
                Write-Host "Filtered -> $outpath"
                # Mark as processed by storing key
                $state[$key] = @{ path = $full; out = $outpath; ts = (Get-Date).ToString("o") }
                Save-State $state
            } else {
                Write-Warning "Filter script failed for $full (exit $($proc.ExitCode))"
            }
        }
    } catch {
        Write-Warning "Watcher loop error: $_"
    }
    Start-Sleep -Seconds $PollSeconds
}
