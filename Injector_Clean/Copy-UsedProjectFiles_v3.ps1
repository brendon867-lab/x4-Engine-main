
<#
.SYNOPSIS
  Copy only the files actually used by a Visual Studio solution into a fresh folder.
  v3 adds:
    - -NewSolutionName "4_ai_phase1.sln" (optional rename)
    - -PlaceSolutionAtRoot (moves .sln to the destination root instead of preserving deep folder)
    - -SkipBuild (skip MSBuild step if you already have .tlog files)

.PARAMETERS
  -SolutionPath       Path to your .sln (required)
  -Destination        Target folder or a file path (we use its directory)
  -Root               Optional source root; defaults to folder containing SolutionPath
  -Configuration      Default: Release
  -Platform           Default: x64
  -MSBuildPath        Optional path to MSBuild.exe
  -NewSolutionName    Optional: rename the copied .sln to this name at the destination
  -PlaceSolutionAtRoot Switch: move/rename the sln to the destination root
  -SkipBuild          Switch: skip the MSBuild rebuild (uses existing .tlog files if present)
#>

[CmdletBinding()]
param(
  [Parameter(Mandatory=$true)]
  [string]$SolutionPath,
  [Parameter(Mandatory=$true)]
  [string]$Destination,
  [string]$Root = "",
  [string]$Configuration = "Release",
  [string]$Platform = "x64",
  [string]$MSBuildPath = "",
  [string]$NewSolutionName = "",
  [switch]$PlaceSolutionAtRoot,
  [switch]$SkipBuild
)

$ErrorActionPreference = "Stop"

function Resolve-MSBuild {
  param([string]$HintPath)
  if ($HintPath -and (Test-Path $HintPath)) { return (Resolve-Path $HintPath).Path }

  $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
  if (Test-Path $vswhere) {
    $msbuild = & $vswhere -latest -requires Microsoft.Component.MSBuild -find "MSBuild\**\Bin\MSBuild.exe" 2>$null | Select-Object -First 1
    if ($msbuild -and (Test-Path $msbuild)) { return $msbuild }
  }

  $cands = @(
    "C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe",
    "C:\Program Files\Microsoft Visual Studio\2022\Professional\MSBuild\Current\Bin\MSBuild.exe",
    "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\MSBuild\Current\Bin\MSBuild.exe"
  )
  foreach($c in $cands){ if(Test-Path $c){ return $c } }

  throw "MSBuild.exe not found. Specify -MSBuildPath explicitly."
}

function New-CleanDir {
  param([string]$Path)
  if (-not (Test-Path $Path)) {
    New-Item -ItemType Directory -Path $Path -Force | Out-Null
  }
}

function Add-IfExists {
  param([System.Collections.Generic.HashSet[string]]$Set, [string]$Path)
  if ([string]::IsNullOrWhiteSpace($Path)) { return }
  try {
    $resolved = Resolve-Path $Path -ErrorAction Stop
    $Set.Add($resolved.Path) | Out-Null
  } catch {}
}

function Is-Under {
  param([string]$Child, [string]$Root)
  try {
    $c = (Resolve-Path $Child).Path.ToLowerInvariant()
    $r = (Resolve-Path $Root).Path.ToLowerInvariant()
  } catch { return $false }
  return $c.StartsWith($r)
}

$ExcludeDirs = @(
  "\.git\", "\.vs\", "\.cache\", "\.idea\", "\.vscode\", "\.suo$", "\.user$",
  "\bin\", "\obj\", "\ipch\", "\x64\", "\x86\", "\arm64\", "\out\", "\build\"
)

function Should-Exclude {
  param([string]$Path, [string]$Root)
  try {
    $rootPath = (Resolve-Path $Root).Path
  } catch { return $false }
  $rel = (Resolve-Path $Path).Path
  if ($rel.StartsWith($rootPath)) { $rel = $rel.Substring($rootPath.Length) }
  $rel = $rel.Replace("/", "\")
  foreach ($pat in $ExcludeDirs) {
    if ($rel -match [regex]::Escape($pat).Replace("\\", "\\\\")) { return $true }
  }
  return $false
}

function Copy-PreservingLayout {
  param(
    [System.Collections.Generic.HashSet[string]]$Files,
    [string]$Root,
    [string]$Dest
  )
  $copied = 0
  foreach ($f in $Files) {
    if (-not (Test-Path $f)) { continue }
    if (-not (Is-Under -Child $f -Root $Root)) { continue }
    if (Should-Exclude -Path $f -Root $Root) { continue }

    $srcResolved = (Resolve-Path $f).Path
    $rootResolved = (Resolve-Path $Root).Path
    $rel = $srcResolved
    if ($srcResolved.StartsWith($rootResolved)) { $rel = $srcResolved.Substring($rootResolved.Length).TrimStart('\') }
    $target = Join-Path $Dest $rel
    $targetDir = Split-Path $target -Parent
    if (-not (Test-Path $targetDir)) { New-Item -ItemType Directory -Path $targetDir -Force | Out-Null }
    Copy-Item $srcResolved $target -Force
    $copied++
  }
  return $copied
}

function Gather-ProjectItems {
  param([string]$ProjectPath, [string]$Root, [System.Collections.Generic.HashSet[string]]$Collector)

  [xml]$xml = Get-Content $ProjectPath
  $ns = $xml.DocumentElement.NamespaceURI
  $nsmgr = New-Object System.Xml.XmlNamespaceManager($xml.NameTable)
  if ($ns) { $nsmgr.AddNamespace("msb", $ns) }

  $xpath = if ($ns) { "//msb:*[@Include]" } else { "//*[@Include]" }
  $nodes = $xml.SelectNodes($xpath, $nsmgr)

  $projDir = Split-Path $ProjectPath -Parent
  foreach ($n in $nodes) {
    $inc = $n.GetAttribute("Include")
    if ([string]::IsNullOrWhiteSpace($inc)) { continue }
    $p = if ([System.IO.Path]::IsPathRooted($inc)) { $inc } else { Join-Path $projDir $inc }
    if (Test-Path $p -and (Is-Under -Child $p -Root $Root)) {
      $Collector.Add((Resolve-Path $p).Path) | Out-Null
    }
  }

  Add-IfExists -Set $Collector -Path $ProjectPath
  Get-ChildItem -Path $projDir -Filter "$(Split-Path $ProjectPath -LeafBase).*" -ErrorAction SilentlyContinue | ForEach-Object {
    if ($_.Extension -in ".vcxproj.filters", ".props", ".targets") {
      Add-IfExists -Set $Collector -Path $_.FullName
    }
  }
}

function Gather-TLogInputs {
  param([string]$Root, [System.Collections.Generic.HashSet[string]]$Collector)
  $tlogs = Get-ChildItem -Path $Root -Recurse -Filter "*.tlog" -ErrorAction SilentlyContinue
  foreach ($t in $tlogs) {
    $lines = Get-Content $t.FullName -ErrorAction SilentlyContinue
    foreach ($line in $lines) {
      $s = ($line -replace '^[\^\@\#\?\!\:]+', '').Trim()
      if ([string]::IsNullOrWhiteSpace($s)) { continue }
      if (-not (Test-Path $s)) { continue }
      if (-not (Is-Under -Child $s -Root $Root)) { continue }
      $Collector.Add((Resolve-Path $s).Path) | Out-Null
    }
  }
}

function Gather-RepoMeta {
  param([string]$Root, [System.Collections.Generic.HashSet[string]]$Collector)
  $meta = @(
    ".editorconfig", ".gitattributes", ".gitignore",
    "README.md", "LICENSE",
    "Directory.Build.props", "Directory.Build.targets",
    "global.json",
    "NuGet.Config", "nuget.config", "packages.config", "Directory.Packages.props",
    "vcpkg.json", "vcpkg-configuration.json", "vcpkg-lock.json",
    "CMakeLists.txt", "CMakePresets.json", "CTestConfig.cmake",
    "build.bat", "build.ps1", "configure.bat", "configure.ps1"
  )
  foreach ($m in $meta) {
    $p = Join-Path $Root $m
    if (Test-Path $p) { $Collector.Add((Resolve-Path $p).Path) | Out-Null }
  }
}

# --- Sanitize incoming values (trim quotes/whitespace) ---
$SolutionPath = $SolutionPath.Trim().Trim('"')
$Destination  = $Destination.Trim().Trim('"')
$Root         = $Root.Trim().Trim('"')
$MSBuildPath  = $MSBuildPath.Trim().Trim('"')
$NewSolutionName = $NewSolutionName.Trim().Trim('"')

# If Destination looks like a file (has extension), use its directory
if ([System.IO.Path]::HasExtension($Destination)) {
  $Destination = Split-Path $Destination -Parent
}

# Resolve paths
$SolutionPath = (Resolve-Path $SolutionPath).Path
if (-not $Root) { $Root = Split-Path $SolutionPath -Parent } else { $Root = (Resolve-Path $Root).Path }

Write-Host "Source root: $Root"
Write-Host "Solution:    $SolutionPath"
Write-Host "Destination: $Destination"

New-CleanDir -Path $Destination

# Build (optional)
if (-not $SkipBuild) {
  $msbuild = Resolve-MSBuild -HintPath $MSBuildPath
  Write-Host "Using MSBuild: $msbuild"
  Write-Host "Building $SolutionPath ($Configuration|$Platform) to generate dependency info..."
  & $msbuild $SolutionPath /t:Rebuild /m "/p:Configuration=$Configuration;Platform=$Platform;TrackFileAccess=true" /v:m
} else {
  Write-Host "Skipping build (-SkipBuild)."
  $msbuild = "(skipped)"
}

$files = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)

Add-IfExists -Set $files -Path $SolutionPath

$projects = Get-ChildItem -Path $Root -Recurse -Include *.vcxproj,*.csproj -ErrorAction SilentlyContinue
foreach ($proj in $projects) {
  Gather-ProjectItems -ProjectPath $proj.FullName -Root $Root -Collector $files
}

Gather-TLogInputs -Root $Root -Collector $files
Gather-RepoMeta -Root $Root -Collector $files

$copied = Copy-PreservingLayout -Files $files -Root $Root -Dest $Destination

# --- Optionally place/rename the .sln at the destination root ---
$rootResolved = (Resolve-Path $Root).Path
$destResolved = (Resolve-Path $Destination).Path
$relSln = (Resolve-Path $SolutionPath).Path.Substring($rootResolved.Length).TrimStart('\')
$destSlnDeep = Join-Path $destResolved $relSln

$finalSlnName = if ($NewSolutionName) { $NewSolutionName } else { Split-Path $SolutionPath -Leaf }
$destSlnRoot  = Join-Path $destResolved $finalSlnName

if ($PlaceSolutionAtRoot) {
  # Ensure the deep copy exists (it should); then copy/move to root with optional rename
  if (Test-Path $destSlnDeep) {
    Copy-Item $destSlnDeep $destSlnRoot -Force
  } else {
    # If for some reason it wasn't copied (edge case), copy directly from source
    Copy-Item $SolutionPath $destSlnRoot -Force
  }
  Write-Host "Placed solution at destination root: $destSlnRoot"
}

# --- Write manifest ---
$manifest = Join-Path $Destination "_copied_manifest.txt"
"Copied on: $(Get-Date -Format o)" | Out-File $manifest -Encoding UTF8
"Source: $Root" | Out-File $manifest -Append -Encoding UTF8
"Solution: $SolutionPath" | Out-File $manifest -Append -Encoding UTF8
"Destination: $Destination" | Out-File $manifest -Append -Encoding UTF8
"Configuration: $Configuration" | Out-File $manifest -Append -Encoding UTF8
"Platform: $Platform" | Out-File $manifest -Append -Encoding UTF8
"MSBuild: $msbuild" | Out-File $manifest -Append -Encoding UTF8
"NewSolutionName: $finalSlnName" | Out-File $manifest -Append -Encoding UTF8
"PlacedAtRoot: $($PlaceSolutionAtRoot.IsPresent)" | Out-File $manifest -Append -Encoding UTF8
"" | Out-File $manifest -Append -Encoding UTF8
"Total files copied: $copied" | Out-File $manifest -Append -Encoding UTF8
"" | Out-File $manifest -Append -Encoding UTF8
"Files:" | Out-File $manifest -Append -Encoding UTF8
$files | Sort-Object | ForEach-Object {
  $_.Replace($rootResolved, "")
} | Out-File $manifest -Append -Encoding UTF8

Write-Host "`nDone. $copied files copied."
if ($PlaceSolutionAtRoot) {
  Write-Host "Final solution path: $destSlnRoot"
}
Write-Host "Open $manifest to review what was included."
