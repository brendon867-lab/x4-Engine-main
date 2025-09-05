param(
  [string]$BuildDir = "build_injector"
)

$root = Split-Path -Path $MyInvocation.MyCommand.Definition -Parent | Split-Path -Parent
$target = Join-Path $root $BuildDir
$source = Join-Path $target "compile_commands.json"
$link = Join-Path $root "compile_commands.json"

if (-Not (Test-Path $target)) {
  Write-Host "Build dir '$BuildDir' not found. Run CMake configure first (via CMake Tools or 'cmake -S . -B $BuildDir')." -ForegroundColor Yellow
  exit 1
}

if (-Not (Test-Path $source)) {
  Write-Host "No compile_commands.json in '$target'. Configure the project with -DCMAKE_EXPORT_COMPILE_COMMANDS=ON and re-run." -ForegroundColor Yellow
  exit 1
}

if (Test-Path $link) {
  Write-Host "Existing compile_commands.json link/file found at repo root. Backing up to compile_commands.json.bak" -ForegroundColor Cyan
  Move-Item -Path $link -Destination (Join-Path $root "compile_commands.json.bak") -Force
}

New-Item -ItemType SymbolicLink -Path $link -Target $source | Out-Null
Write-Host "Created symbolic link: $link -> $source" -ForegroundColor Green
