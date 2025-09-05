# X4 Engine Data Extractor - Focused Analysis
# Extracts the most important data for AI engine development

param(
    [string]$JsonPath = "C:\Users\brend\Documents\GitHub\Injector\temp\json",
    [string]$OutputPath = "C:\Users\brend\Documents\GitHub\Injector\temp"
)

Write-Host "=== X4 Engine Data Extractor ===" -ForegroundColor Green
Write-Host "Analyzing JSON data for engine development..."
Write-Host ""

# 1. EXTRACT GAME FILES (Most Important for Engine)
Write-Host "🎯 EXTRACTING GAME FILES..." -ForegroundColor Cyan
$scanFile = Join-Path $JsonPath "x4_injector.out.scan.ndjson"
$gameFiles = @()

if (Test-Path $scanFile) {
    $allScans = Get-Content $scanFile -Raw | ForEach-Object { $_ -split "`n" | Where-Object { $_.Trim() -ne "" } }
    
    Write-Host "Processing $($allScans.Count) file scan entries..."
    
    $gameFileTypes = @("*.xml", "*.dat", "*.lua", "*.cat", "*.save", "*.cfg", "*.ini", "*.json")
    
    foreach ($line in $allScans) {
        try {
            $scan = $line | ConvertFrom-Json
            $path = $scan.path
            
            # Check if it's a game-related file
            $isGameFile = $false
            foreach ($pattern in $gameFileTypes) {
                if ($path -like $pattern -or $path -like "*X4*" -or $path -like "*Extensions*" -or $path -like "*mods*") {
                    $isGameFile = $true
                    break
                }
            }
            
            if ($isGameFile) {
                $gameFiles += @{
                    path = $path
                    size = $scan.size
                    type = [System.IO.Path]::GetExtension($path)
                    directory = [System.IO.Path]::GetDirectoryName($path)
                }
            }
        } catch {
            # Skip malformed JSON lines
        }
    }
    
    Write-Host "✅ Found $($gameFiles.Count) game-related files" -ForegroundColor Green
}

# 2. EXTRACT MEMORY REGIONS (Important for live monitoring)
Write-Host ""
Write-Host "🧠 EXTRACTING MEMORY REGIONS..." -ForegroundColor Cyan
$memoryFile = Join-Path $JsonPath "x4_injector.MemoryRegion.memory_region.ndjson"
$memoryRegions = @()

if (Test-Path $memoryFile) {
    $allRegions = Get-Content $memoryFile -Raw | ForEach-Object { $_ -split "`n" | Where-Object { $_.Trim() -ne "" } }
    
    foreach ($line in $allRegions) {
        try {
            $region = $line | ConvertFrom-Json
            
            # Focus on executable regions and large private memory
            if ($region.memory_type -eq "Image" -or 
                ($region.memory_type -eq "Private" -and $region.size -gt 1048576)) {
                
                $memoryRegions += @{
                    base_address = $region.base_address
                    size = $region.size
                    memory_type = $region.memory_type
                    module = $region.module
                    protect = $region.protect
                }
            }
        } catch {
            # Skip malformed JSON lines
        }
    }
    
    Write-Host "✅ Found $($memoryRegions.Count) important memory regions" -ForegroundColor Green
}

# 3. EXTRACT FLOAT VALUES (Game coordinates, health, etc.)
Write-Host ""
Write-Host "📊 EXTRACTING USEFUL FLOAT VALUES..." -ForegroundColor Cyan
$floatFile = Join-Path $JsonPath "x4_injector.MemoryData.float_value.ndjson"
$interestingFloats = @()

if (Test-Path $floatFile) {
    # Sample first 5000 lines to avoid memory issues
    $floatLines = Get-Content $floatFile | Select-Object -First 5000
    
    foreach ($line in $floatLines) {
        try {
            $float = $line | ConvertFrom-Json
            $value = $float.value
            
            # Look for values that could be coordinates, health, shields, etc.
            if (($value -gt 0.1 -and $value -lt 10000) -or  # Reasonable game values
                ($value -gt 10000 -and $value -lt 1000000)) { # Coordinates
                
                $interestingFloats += @{
                    address = $float.address
                    value = $value
                    timestamp = $float.ts
                    category = if ($value -lt 100) { "gameplay_value" } else { "coordinate" }
                }
            }
        } catch {
            # Skip malformed JSON lines
        }
    }
    
    Write-Host "✅ Found $($interestingFloats.Count) interesting float values" -ForegroundColor Green
}

# 4. EXTRACT SHIP DETECTION DATA
Write-Host ""
Write-Host "🚀 EXTRACTING SHIP DATA..." -ForegroundColor Cyan
$shipFile = Join-Path $JsonPath "x4_injector.MemoryEvent.ship_detected.ndjson"
$ships = @()

if (Test-Path $shipFile) {
    $shipLines = Get-Content $shipFile -Raw | ForEach-Object { $_ -split "`n" | Where-Object { $_.Trim() -ne "" } }
    
    foreach ($line in $shipLines) {
        try {
            $ship = $line | ConvertFrom-Json
            
            # Filter for ships with reasonable position values
            if ($ship.position.x -gt -1000000 -and $ship.position.x -lt 1000000 -and
                $ship.position.y -gt -1000000 -and $ship.position.y -lt 1000000) {
                
                $ships += @{
                    position = $ship.position
                    health = $ship.health
                    shield = $ship.shield
                    name = $ship.name
                    timestamp = $ship.ts
                }
            }
        } catch {
            # Skip malformed JSON lines
        }
    }
    
    Write-Host "✅ Found $($ships.Count) ship detections" -ForegroundColor Green
}

# 5. COMPILE ENGINE-READY DATA
Write-Host ""
Write-Host "📋 COMPILING ENGINE DATA..." -ForegroundColor Yellow

$engineData = @{
    extraction_timestamp = (Get-Date).ToString("yyyy-MM-dd HH:mm:ss")
    
    # Most important for engine: Game file locations
    game_files = @{
        total_count = $gameFiles.Count
        by_type = ($gameFiles | Group-Object type | ForEach-Object { @{ $_.Name = $_.Count } })
        xml_files = ($gameFiles | Where-Object { $_.type -eq ".xml" } | Select-Object -First 50)
        lua_files = ($gameFiles | Where-Object { $_.type -eq ".lua" } | Select-Object -First 50)
        dat_files = ($gameFiles | Where-Object { $_.type -eq ".dat" } | Select-Object -First 50)
        key_directories = ($gameFiles | ForEach-Object { $_.directory } | Sort-Object -Unique | Select-Object -First 20)
    }
    
    # Important for live monitoring
    memory_regions = @{
        total_count = $memoryRegions.Count
        executable_modules = ($memoryRegions | Where-Object { $_.memory_type -eq "Image" } | Select-Object -First 20)
        large_private_regions = ($memoryRegions | Where-Object { $_.memory_type -eq "Private" } | Select-Object -First 10)
    }
    
    # Useful for game state tracking
    game_data = @{
        ships = @{
            count = $ships.Count
            sample = ($ships | Select-Object -First 10)
        }
        interesting_memory_values = @{
            count = $interestingFloats.Count
            gameplay_values = ($interestingFloats | Where-Object { $_.category -eq "gameplay_value" } | Select-Object -First 20)
            coordinates = ($interestingFloats | Where-Object { $_.category -eq "coordinate" } | Select-Object -First 20)
        }
    }
    
    # Summary for engine development
    recommendations = @(
        "Focus on XML files for game configuration and ship definitions",
        "Monitor large private memory regions for live game state",
        "Track coordinate-range float values for position data",
        "Use DAT files for game assets and content",
        "Monitor ship detection events for real-time tracking"
    )
}

# Save the compiled data
$outputFile = Join-Path $OutputPath "engine_ready_data.json"
$engineData | ConvertTo-Json -Depth 8 | Out-File -FilePath $outputFile -Encoding UTF8

# Create a human-readable summary
$summaryFile = Join-Path $OutputPath "engine_data_summary.md"
$summary = @"
# X4 Engine Data Analysis Summary

**Generated:** $($engineData.extraction_timestamp)

## 🎯 Game Files Discovered
- **Total Files:** $($engineData.game_files.total_count)
- **XML Files:** $(($engineData.game_files.xml_files | Measure-Object).Count) (game configuration, ship definitions)
- **LUA Files:** $(($engineData.game_files.lua_files | Measure-Object).Count) (scripting, mods)
- **DAT Files:** $(($engineData.game_files.dat_files | Measure-Object).Count) (game assets)

### Key Directories:
$($engineData.game_files.key_directories | ForEach-Object { "- $_" } | Out-String)

## 🧠 Memory Analysis
- **Total Regions:** $($engineData.memory_regions.total_count)
- **Executable Modules:** $(($engineData.memory_regions.executable_modules | Measure-Object).Count)
- **Large Private Regions:** $(($engineData.memory_regions.large_private_regions | Measure-Object).Count)

## 🚀 Game State Data
- **Ships Detected:** $($engineData.game_data.ships.count)
- **Useful Memory Values:** $($engineData.game_data.interesting_memory_values.count)
- **Coordinate Values:** $(($engineData.game_data.interesting_memory_values.coordinates | Measure-Object).Count)
- **Gameplay Values:** $(($engineData.game_data.interesting_memory_values.gameplay_values | Measure-Object).Count)

## 🎯 Recommendations for Engine Development
$($engineData.recommendations | ForEach-Object { "1. $_" } | Out-String)

## 📁 Output Files
- **Compiled Data:** $outputFile
- **Summary Report:** $summaryFile

## 🚀 Next Steps
1. **Parse XML files** for ship definitions and game configuration
2. **Monitor memory regions** for real-time game state changes  
3. **Track coordinate values** for position/movement data
4. **Analyze LUA files** for game logic and modding capabilities
5. **Use DAT files** for asset and content information
"@

$summary | Out-File -FilePath $summaryFile -Encoding UTF8

# Display results
Write-Host ""
Write-Host "🎉 ENGINE DATA EXTRACTION COMPLETE!" -ForegroundColor Green
Write-Host ""
Write-Host "📊 RESULTS:" -ForegroundColor Cyan
Write-Host "  Game Files: $($engineData.game_files.total_count)"
Write-Host "  Memory Regions: $($engineData.memory_regions.total_count)"
Write-Host "  Ship Detections: $($engineData.game_data.ships.count)"
Write-Host "  Useful Memory Values: $($engineData.game_data.interesting_memory_values.count)"
Write-Host ""
Write-Host "📁 OUTPUT FILES:" -ForegroundColor Yellow
Write-Host "  🔧 Engine Data: $outputFile"
Write-Host "  📋 Summary: $summaryFile"
Write-Host ""
Write-Host "✨ Ready for engine development!" -ForegroundColor Green