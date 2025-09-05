# X4 Engine Data Compiler
# Analyzes JSON scan data and compiles useful information for the AI engine

param(
    [string]$JsonPath = "C:\Users\brend\Documents\GitHub\Injector\temp\json",
    [string]$OutputPath = "C:\Users\brend\Documents\GitHub\Injector\temp\engine_data.json"
)

Write-Host "=== X4 Engine Data Compiler ===" -ForegroundColor Green
Write-Host "Input: $JsonPath"
Write-Host "Output: $OutputPath"
Write-Host ""

# Initialize results structure
$engineData = @{
    scan_timestamp = (Get-Date).ToString("yyyy-MM-dd HH:mm:ss")
    data_sources = @{}
    game_objects = @{
        ships = @()
        memory_regions = @()
        file_scans = @()
    }
    statistics = @{
        total_memory_regions = 0
        total_ships_detected = 0
        total_files_scanned = 0
        memory_data_points = @{
            float_values = 0
            double_values = 0
            uint32_values = 0
            pointers = 0
            ascii_strings = 0
            utf16_strings = 0
        }
    }
    useful_memory_addresses = @()
    game_file_paths = @()
}

# Check available data files
$jsonFiles = Get-ChildItem -Path $JsonPath -Filter "*.ndjson" -ErrorAction SilentlyContinue
if (-not $jsonFiles) {
    Write-Warning "No JSON files found in $JsonPath"
    exit 1
}

Write-Host "Found $($jsonFiles.Count) JSON data files:" -ForegroundColor Cyan
$jsonFiles | ForEach-Object { 
    $sizeMB = [math]::Round($_.Length/1MB, 2)
    Write-Host "  $($_.Name) ($sizeMB MB)"
    $engineData.data_sources[$_.BaseName] = @{
        size_mb = $sizeMB
        path = $_.FullName
        processed = $false
    }
}
Write-Host ""

# Process ship detection data
$shipFile = Join-Path $JsonPath "x4_injector.MemoryEvent.ship_detected.ndjson"
if (Test-Path $shipFile) {
    Write-Host "Processing ship detection data..." -ForegroundColor Yellow
    try {
        $ships = Get-Content $shipFile | ConvertFrom-Json
        $engineData.statistics.total_ships_detected = $ships.Count
        
        # Extract ships with valid positions and reasonable values
        $validShips = $ships | Where-Object { 
            $_.position.x -gt -100000 -and $_.position.x -lt 100000 -and
            $_.position.y -gt -100000 -and $_.position.y -lt 100000 -and
            $_.position.z -gt -100000 -and $_.position.z -lt 100000 -and
            $_.health -gt 0 -and $_.health -lt 10000
        }
        
        $engineData.game_objects.ships = $validShips | Select-Object -First 50 | ForEach-Object {
            @{
                timestamp = $_.ts
                position = $_.position
                health = $_.health
                shield = $_.shield
                name = $_.name
            }
        }
        
        Write-Host "  Found $($ships.Count) ship detections, $($validShips.Count) with valid data"
        $engineData.data_sources["x4_injector.MemoryEvent.ship_detected"].processed = $true
    } catch {
        Write-Warning "Failed to process ship data: $_"
    }
}

# Process memory region data
$memoryFile = Join-Path $JsonPath "x4_injector.MemoryRegion.memory_region.ndjson"
if (Test-Path $memoryFile) {
    Write-Host "Processing memory regions..." -ForegroundColor Yellow
    try {
        $regions = Get-Content $memoryFile | ConvertFrom-Json
        $engineData.statistics.total_memory_regions = $regions.Count
        
        # Focus on game-related modules
        $gameRegions = $regions | Where-Object { 
            $_.module -like "*X4*" -or 
            $_.module -like "*Game*" -or
            $_.memory_type -eq "Private" -and $_.size -gt 1MB
        }
        
        $engineData.game_objects.memory_regions = $gameRegions | Select-Object -First 20 | ForEach-Object {
            @{
                base_address = $_.base_address
                size = $_.size
                memory_type = $_.memory_type
                module = $_.module
                protect = $_.protect
                bytes_read = $_.bytes_read
            }
        }
        
        Write-Host "  Found $($regions.Count) memory regions, $($gameRegions.Count) game-related"
        $engineData.data_sources["x4_injector.MemoryRegion.memory_region"].processed = $true
    } catch {
        Write-Warning "Failed to process memory region data: $_"
    }
}

# Process file scan data
$scanFile = Join-Path $JsonPath "x4_injector.out.scan.ndjson"
if (Test-Path $scanFile) {
    Write-Host "Processing file scan data..." -ForegroundColor Yellow
    try {
        $scans = Get-Content $scanFile | ConvertFrom-Json
        $engineData.statistics.total_files_scanned = $scans.Count
        
        # Extract game-related files
        $gameFiles = $scans | Where-Object { 
            $_.path -like "*X4*" -or 
            $_.path -like "*.xml" -or 
            $_.path -like "*.dat" -or 
            $_.path -like "*.lua" -or
            $_.path -like "*.save" -or
            $_.path -like "*.cat"
        }
        
        $engineData.game_objects.file_scans = $gameFiles | Select-Object -First 100 | ForEach-Object {
            @{
                path = $_.path
                size = $_.size
                timestamp = $_.timestamp
            }
        }
        
        # Extract interesting file paths for future reference
        $engineData.game_file_paths = $gameFiles | ForEach-Object { $_.path } | Sort-Object -Unique
        
        Write-Host "  Found $($scans.Count) scanned files, $($gameFiles.Count) game-related"
        $engineData.data_sources["x4_injector.out.scan"].processed = $true
    } catch {
        Write-Warning "Failed to process file scan data: $_"
    }
}

# Sample memory data for interesting patterns
$memoryDataTypes = @("float_value", "double_value", "uint32_value", "pointer_value")
foreach ($dataType in $memoryDataTypes) {
    $memFile = Join-Path $JsonPath "x4_injector.MemoryData.$dataType.ndjson"
    if (Test-Path $memFile) {
        Write-Host "Sampling memory data: $dataType..." -ForegroundColor Yellow
        try {
            # Sample first 1000 lines to avoid memory issues
            $sample = Get-Content $memFile | Select-Object -First 1000 | ConvertFrom-Json
            $engineData.statistics.memory_data_points[$dataType.Replace("_value", "s")] = $sample.Count
            
            # Look for interesting value patterns
            if ($dataType -eq "float_value") {
                $interestingFloats = $sample | Where-Object { 
                    $_.value -gt 0 -and $_.value -lt 100000 -and 
                    ($_.value -gt 1 -or ($_.value -gt 0.01 -and $_.value -lt 1))
                } | Select-Object -First 20
                
                if ($interestingFloats) {
                    $engineData.useful_memory_addresses += $interestingFloats | ForEach-Object {
                        @{
                            address = $_.address
                            type = "float"
                            value = $_.value
                            timestamp = $_.ts
                        }
                    }
                }
            }
            
            $engineData.data_sources["x4_injector.MemoryData.$dataType"].processed = $true
        } catch {
            Write-Warning "Failed to process $dataType data: $_"
        }
    }
}

# Generate summary statistics
Write-Host ""
Write-Host "=== Analysis Summary ===" -ForegroundColor Green
Write-Host "Ships detected: $($engineData.statistics.total_ships_detected)"
Write-Host "Memory regions: $($engineData.statistics.total_memory_regions)"
Write-Host "Files scanned: $($engineData.statistics.total_files_scanned)"
Write-Host "Game files found: $($engineData.game_file_paths.Count)"
Write-Host "Useful memory addresses: $($engineData.useful_memory_addresses.Count)"

# Save compiled data
try {
    $engineData | ConvertTo-Json -Depth 10 | Out-File -FilePath $OutputPath -Encoding UTF8
    Write-Host ""
    Write-Host "✅ Engine data compiled successfully: $OutputPath" -ForegroundColor Green
    
    # Also create a summary report
    $reportPath = $OutputPath.Replace(".json", "_summary.txt")
    $report = @"
X4 Engine Data Analysis Report
Generated: $($engineData.scan_timestamp)

DATA SOURCES PROCESSED:
$($engineData.data_sources.Keys | ForEach-Object { "  $_ : $(if($engineData.data_sources[$_].processed){'✅'}else{'❌'}) ($($engineData.data_sources[$_].size_mb) MB)" } | Out-String)

GAME OBJECTS DETECTED:
  Ships: $($engineData.statistics.total_ships_detected) total, $($engineData.game_objects.ships.Count) with valid data
  Memory Regions: $($engineData.statistics.total_memory_regions) total, $($engineData.game_objects.memory_regions.Count) game-related
  Files: $($engineData.statistics.total_files_scanned) scanned, $($engineData.game_file_paths.Count) game-related

MEMORY DATA ANALYSIS:
  Float values: $($engineData.statistics.memory_data_points.floats) sampled
  Double values: $($engineData.statistics.memory_data_points.doubles) sampled  
  Uint32 values: $($engineData.statistics.memory_data_points.uint32s) sampled
  Pointers: $($engineData.statistics.memory_data_points.pointers) sampled
  Useful addresses found: $($engineData.useful_memory_addresses.Count)

RECOMMENDATIONS FOR ENGINE:
1. Focus on ship position data - $($engineData.game_objects.ships.Count) valid ship objects available
2. Monitor memory regions in game modules for real-time data
3. Use game file paths for configuration and mod detection
4. Track useful memory addresses for live game state monitoring

OUTPUT FILES:
  Compiled data: $OutputPath
  Summary report: $reportPath
"@
    
    $report | Out-File -FilePath $reportPath -Encoding UTF8
    Write-Host "📋 Summary report: $reportPath" -ForegroundColor Cyan
    
} catch {
    Write-Error "Failed to save compiled data: $_"
    exit 1
}

Write-Host ""
Write-Host "✨ Analysis complete! Use the compiled data for engine development." -ForegroundColor Green