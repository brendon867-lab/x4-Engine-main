param(
  [string]$Root = "C:\Program Files (x86)\Steam\steamapps\common\X4 Foundations",
  [string]$FilterFile = "C:\Users\brend\Documents\GitHub\Injector\temp\scan_filter.json"
)

if (!(Test-Path $FilterFile)) { Write-Host "Filter file not found: $FilterFile"; exit 1 }

$filter = Get-Content $FilterFile | ConvertFrom-Json
$exts = @{}
if ($filter.extensions) { foreach($e in $filter.extensions){ $exts[$e.ToLower()] = $true } }
$include = @(); if ($filter.include_substrings) { $include = $filter.include_substrings | ForEach-Object { $_.ToLower() } }
$exclude = @(); if ($filter.exclude_substrings) { $exclude = $filter.exclude_substrings | ForEach-Object { $_.ToLower() } }
$maxSize = 0; if ($filter.max_size_bytes) { $maxSize = [int64]$filter.max_size_bytes }

$total = 0
$matched = 0
$excludedSize = 0
$excludedExt = 0
$excludedInc = 0
$excludedExc = 0

Write-Host "Dry-run scanning: $Root"
Get-ChildItem -Path $Root -Recurse -File -ErrorAction SilentlyContinue | ForEach-Object {
  $total++
  $ext = [System.IO.Path]::GetExtension($_.Name).ToLower()
  if ($exts.Count -gt 0 -and -not $exts.ContainsKey($ext)) { $excludedExt++; return }
  $fnameLower = $_.Name.ToLower()
  foreach($ex in $exclude){ if ($fnameLower.Contains($ex)) { $excludedExc++; return } }
  if ($include.Count -gt 0) {
    $incOk = $false; foreach($inc in $include){ if ($fnameLower.Contains($inc)) { $incOk = $true; break } }
    if (-not $incOk) { $excludedInc++; return }
  }
  if ($maxSize -gt 0 -and $_.Length -gt $maxSize) { $excludedSize++; return }
  $matched++
}

$result = [pscustomobject]@{
  root = $Root
  total_files = $total
  matched = $matched
  percent_matched = if ($total -gt 0) { [math]::Round(($matched / $total)*100,2) } else { 0 }
  excluded_wrong_extension = $excludedExt
  excluded_missing_include = $excludedInc
  excluded_exclude_substring = $excludedExc
  excluded_size = $excludedSize
  filter_file = $FilterFile
}
$result | ConvertTo-Json -Depth 4