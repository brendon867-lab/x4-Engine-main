param(
    [string]$preset = "memory_both",
    [string]$repoRoot = "C:\Users\brend\Documents\GitHub\Injector"
)

$presets = @{
    "memory_event" = "$repoRoot\temp\scan_filter_memoryevent.json"
    "memory_extract" = "$repoRoot\temp\scan_filter_memoryextract.json"
    "memory_both" = "$repoRoot\temp\scan_filter_memory_both.json"
}

if (-not $presets.ContainsKey($preset)) {
    Write-Error "Unknown preset: $preset. Available: $($presets.Keys -join ', ')"
    exit 2
}

$src = $presets[$preset]
$dst = "$repoRoot\temp\scan_filter.json"

Copy-Item -Path $src -Destination $dst -Force
Write-Output "Applied preset '$preset' -> $dst"

# touch a reload marker file the injector may watch (optional)
$reloadMarker = "$repoRoot\temp\scan_filter.reload"
Set-Content -Path $reloadMarker -Value (Get-Date).ToString('o') -Force
Write-Output "Wrote reload marker: $reloadMarker"
