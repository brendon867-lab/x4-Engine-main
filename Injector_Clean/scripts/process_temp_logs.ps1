param(
    [string]$TempDir = "C:\Users\brend\Documents\GitHub\Injector\temp",
    [string]$OutDir = "$PSScriptRoot/../temp/json"
)

if (-not (Test-Path $TempDir)) { throw "TempDir not found: $TempDir" }
if (-not (Test-Path $OutDir)) { New-Item -ItemType Directory -Path $OutDir | Out-Null }

$index = @{}
$now = Get-Date

function Write-NdJsonLine {
    param($Path, $Object)
    $json = $Object | ConvertTo-Json -Depth 6 -Compress
    Add-Content -Path $Path -Value $json
}

# 1. Process outgoing_ipc.log (timestamp + JSON)
$ipcLog = Join-Path $TempDir 'outgoing_ipc.log'
if (Test-Path $ipcLog) {
    $outPath = Join-Path $OutDir 'ipc_events.ndjson'
    Remove-Item $outPath -ErrorAction SilentlyContinue
    Get-Content $ipcLog | ForEach-Object {
        if ($_ -match '^(\d+)\s+(\{.*\})') {
            $ts = [int64]$Matches[1]
            $payload = $Matches[2] | ConvertFrom-Json -ErrorAction SilentlyContinue
            if ($null -ne $payload) {
                Write-NdJsonLine -Path $outPath -Object ([pscustomobject]@{ category='ipc'; epoch_ms=$ts; type=$payload.type; payload=$payload })
            }
        }
    }
    $index['ipc_events'] = @{ file=(Resolve-Path $outPath).Path; count=(Get-Content $outPath | Measure-Object -Line).Lines }
}

# 2. Process x4_injector*.log streaming MemoryData lines
$memOutMap = @{}
Get-ChildItem -Path $TempDir -Filter 'x4_injector*.log' | ForEach-Object {
    $file = $_.FullName
    Get-Content -Path $file | ForEach-Object {
        # Format: DATE TIME [Tag] {json}
        if ($_ -match '^(.+?)\s+\[(\w+)\]\s+(\{.*\})$') {
            $tag = $Matches[2]
            $jsonRaw = $Matches[3]
            try { $obj = $jsonRaw | ConvertFrom-Json } catch { return }
            $outName = "${tag}.ndjson"
            $outPath = Join-Path $OutDir $outName
            if (-not $memOutMap.ContainsKey($outName)) {
                Remove-Item $outPath -ErrorAction SilentlyContinue
                $memOutMap[$outName] = $outPath
            }
            Write-NdJsonLine -Path $outPath -Object ([pscustomobject]@{ category=$tag; ts=$now; data=$obj })
        }
    }
}

foreach ($k in $memOutMap.Keys) {
    $p = $memOutMap[$k]
    $index[$k] = @{ file=(Resolve-Path $p).Path; count=(Get-Content $p | Measure-Object -Line).Lines }
}

# 3. Generate consolidated index file
$indexPath = Join-Path $OutDir 'log_index.json'
$indexMeta = [pscustomobject]@{
    generated = (Get-Date).ToString('o')
    sources = $index
}
$indexMeta | ConvertTo-Json -Depth 6 | Set-Content $indexPath
Write-Host "Wrote index: $indexPath"

# 4. Quick engine-ready summary (counts by tag)
$summaryPath = Join-Path $OutDir 'log_summary.json'
$summary = $index.GetEnumerator() | ForEach-Object { [pscustomobject]@{ name=$_.Key; count=$_.Value.count } }
$summary | ConvertTo-Json -Depth 4 | Set-Content $summaryPath
Write-Host "Wrote summary: $summaryPath"