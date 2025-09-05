<#
.SYNOPSIS
  Verify generated MSBuild (.vcxproj) files for vcpkg_installed references.

.DESCRIPTION
  Scans generated .vcxproj files under a build directory for occurrences of
  "vcpkg_installed". If an explicit installed dir is provided via
  -InstalledDir, the script ensures references include that absolute path; if
  relative references are present while an InstalledDir was requested, the
  script fails (exit code 1) to surface configuration mismatches.

.PARAMETER RepoRoot
  Path to the repo root. Defaults to current working directory.

.PARAMETER BuildDir
  Relative path (from RepoRoot) to the CMake build directory containing
  generated .vcxproj files. Default: "Phase2/engine/build".

.PARAMETER InstalledDir
  Optional absolute installed tree path you expect generated projects to
  reference (for example: C:/path/to/vcpkg_installed). If provided, the
  script checks for occurrences of this string in generated files.

.PARAMETER FailOnRelativeLibs
  When set, treat any relative `vcpkg_installed\...` AdditionalDependencies
  occurrences as an error and exit non-zero.

.EXAMPLE
  .\scripts\verify_vcpkg_paths.ps1 -BuildDir Phase2/engine/build -InstalledDir C:/vcpkg_installed -FailOnRelativeLibs

#>

[CmdletBinding()]
param(
    [string]$RepoRoot = (Get-Location).Path,
    [string]$BuildDir = "Phase2/engine/build",
    [string]$InstalledDir = "",
    [switch]$FailOnRelativeLibs
)

try {
    $repoRootFull = (Resolve-Path -Path $RepoRoot).Path
} catch {
    Write-Error "Cannot resolve RepoRoot path: $RepoRoot"
    exit 2
}

$buildPath = Join-Path -Path $repoRootFull -ChildPath $BuildDir
if (-not (Test-Path $buildPath)) {
    Write-Error "Build directory not found: $buildPath"
    exit 2
}

Write-Host "Scanning generated projects in: $buildPath"

$vcxprojFiles = Get-ChildItem -Path $buildPath -Recurse -Filter '*.vcxproj' -ErrorAction SilentlyContinue
if (-not $vcxprojFiles) {
    Write-Warning "No .vcxproj files found under build directory. Nothing to check."
    exit 0
}

$vcpkgMatches = @()
foreach ($f in $vcxprojFiles) {
    $hits = Select-String -Path $f.FullName -Pattern 'vcpkg_installed' -SimpleMatch -ErrorAction SilentlyContinue
    if ($hits) { $vcpkgMatches += $hits }
}

if (-not $vcpkgMatches) {
    Write-Host "No references to 'vcpkg_installed' found in generated projects."
    exit 0
}

Write-Host "Found references to 'vcpkg_installed' in generated projects:`n"
$vcpkgMatches | ForEach-Object {
    Write-Host "File: $($_.Path) : $($_.Line.Trim())"
}

$relativeProblems = @()
foreach ($m in $vcpkgMatches) {
    $line = $m.Line
    # Normalize slashes for easier checks
    $norm = $line -replace '/', '\'

    # If caller provided an InstalledDir, check whether this line contains that absolute path
    if ($InstalledDir) {
        $installedNorm = $InstalledDir -replace '/', '\'
        if ($norm -notlike "*$installedNorm*") {
            # Check if the occurrence appears as a relative reference (no drive letter before vcpkg_installed)
            if ($norm -match 'vcpkg_installed\\') {
                # Does the line contain a Windows drive letter pattern (C:\ or D:\)?
                if ($norm -notmatch '[A-Za-z]:\\') {
                    $relativeProblems += @{ File = $m.Path; Line = $norm }
                }
            }
        }
    } else {
        # No InstalledDir requested — optionally detect relative occurrences that might be problematic
        if ($FailOnRelativeLibs) {
            if ($norm -match 'vcpkg_installed\\') {
                if ($norm -notmatch '[A-Za-z]:\\') {
                    $relativeProblems += @{ File = $m.Path; Line = $norm }
                }
            }
        }
    }
}

    if ($relativeProblems.Count -gt 0) {
    Write-Error "Detected relative vcpkg_installed references that may cause linker failures when the installed tree isn't present relative to the project build dir:`n"
    foreach ($p in $relativeProblems) {
        Write-Host "- $($p.File) : $($p.Line)"
    }
    exit 1
}

if ($InstalledDir) {
    Write-Host "All vcpkg_installed references appear compatible with requested InstalledDir: $InstalledDir"
}

Write-Host "OK: no actionable relative vcpkg_installed library references found."
exit 0
