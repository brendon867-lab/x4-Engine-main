#!/usr/bin/env powershell
<#
.SYNOPSIS
Monitor and analyze memory dump logs in dump_parts directory

.DESCRIPTION
Watches for new dump_part_*.txt files and analyzes their contents to extract useful patterns:
- ASCII/UTF-16 strings that might be game data
- Memory regions and their types
- Float values that could be coordinates, health, etc.
- Pointer chains and memory addresses
- Summary statistics and interesting patterns

.PARAMETER DumpDir
Directory containing dump_part_*.txt files (default: temp/dump_parts)

.PARAMETER Watch
If specified, continuously monitor for new files and changes

.PARAMETER FilterStrings
If specified, only show string data (ASCII/UTF-16)

.PARAMETER FilterFloats
If specified, only show float values in reasonable game ranges

.PARAMETER MaxLines
Maximum lines to process per file (default: 10000 for performance)
#>

param(
    [string]$DumpDir = "C:\Users\brend\Documents\GitHub\Injector\temp\dump_parts",
    [switch]$Watch,
    [switch]$FilterStrings,
    [switch]$FilterFloats,
    [int]$MaxLines = 10000
)

# Colors for output
$Colors = @{
    Header = "Cyan"
    String = "Green" 
    Float = "Yellow"
    Memory = "Magenta"
    Error = "Red"
    Summary = "White"
}

function Write-ColorOutput {
    param($Text, $Color = "White")
    Write-Host $Text -ForegroundColor $Colors[$Color]
}

function Parse-DumpFile {
    param($FilePath, $MaxLines)
    
    Write-ColorOutput "=== Analyzing: $(Split-Path $FilePath -Leaf) ===" "Header"
    
    $lineCount = 0
    $patterns = @{
        Strings = @()
        Floats = @()
        Regions = @()
        Addresses = @()
        Interesting = @()
    }
    
    try {
        Get-Content $FilePath -ReadCount 1000 | ForEach-Object {
            foreach ($line in $_) {
                $lineCount++
                if ($lineCount -gt $MaxLines) { break }
                
                # Parse JSON lines containing memory data
                if ($line -match '\[MemoryData\].*"type":"([^"]+)"') {
                    $type = $Matches[1]
                    
                    # Extract strings
                    if ($type -eq "ascii_string" -and $line -match '"value":"([^"]+)"') {
                        $value = $Matches[1]
                        if ($value.Length -gt 3 -and $value -match '[a-zA-Z]') {
                            $patterns.Strings += @{
                                Type = "ASCII"
                                Value = $value
                                Line = $lineCount
                            }
                        }
                    }
                    elseif ($type -eq "utf16_string" -and $line -match '"value":"([^"]+)"') {
                        $value = $Matches[1]
                        if ($value.Length -gt 3) {
                            $patterns.Strings += @{
                                Type = "UTF16"
                                Value = $value
                                Line = $lineCount
                            }
                        }
                    }
                    # Extract reasonable float values (could be coordinates, health, etc.)
                    elseif ($type -eq "float_value" -and $line -match '"value":([0-9.-]+)') {
                        $floatValue = [double]$Matches[1]
                        # Filter for reasonable game values (not tiny scientific notation)
                        if ([Math]::Abs($floatValue) -gt 0.001 -and [Math]::Abs($floatValue) -lt 1000000) {
                            $patterns.Floats += @{
                                Value = $floatValue
                                Line = $lineCount
                                Raw = $line
                            }
                        }
                    }
                    # Extract addresses for interesting patterns
                    elseif ($line -match '"address":"(0x[0-9A-Fa-f]+)"') {
                        $address = $Matches[1]
                        $patterns.Addresses += $address
                    }
                }
                elseif ($line -match '\[MemoryRegion\]') {
                    $patterns.Regions += $line
                }
                # Look for interesting keywords in any line
                elseif ($line -match '(?i)(ship|station|credit|health|shield|position|player|X4|Foundations)') {
                    $patterns.Interesting += @{
                        Content = $line.Substring(0, [Math]::Min(200, $line.Length))
                        Line = $lineCount
                    }
                }
            }
            if ($lineCount -gt $MaxLines) { break }
        }
    }
    catch {
        Write-ColorOutput "Error reading file: $_" "Error"
        return $null
    }
    
    return $patterns
}

function Show-Patterns {
    param($Patterns, $FileName)
    
    if (!$Patterns) { return }
    
    Write-ColorOutput "`n--- Summary for $FileName ---" "Summary"
    Write-Host "Lines processed: $($MaxLines)"
    Write-Host "Strings found: $($Patterns.Strings.Count)"
    Write-Host "Reasonable floats: $($Patterns.Floats.Count)" 
    Write-Host "Memory regions: $($Patterns.Regions.Count)"
    Write-Host "Unique addresses: $($Patterns.Addresses | Sort-Object -Unique | Measure-Object).Count"
    Write-Host "Interesting lines: $($Patterns.Interesting.Count)"
    
    if ($FilterStrings -or (!$FilterFloats -and !$FilterStrings)) {
        Write-ColorOutput "`n--- Interesting Strings ---" "String"
        $Patterns.Strings | Sort-Object Value -Unique | Select-Object -First 20 | ForEach-Object {
            Write-Host "[$($_.Type)] $($_.Value)" -ForegroundColor Green
        }
    }
    
    if ($FilterFloats -or (!$FilterFloats -and !$FilterStrings)) {
        Write-ColorOutput "`n--- Reasonable Float Values ---" "Float"
        $Patterns.Floats | Sort-Object Value | Select-Object -First 15 | ForEach-Object {
            Write-Host "Float: $($_.Value)" -ForegroundColor Yellow
        }
    }
    
    if (!$FilterStrings -and !$FilterFloats) {
        Write-ColorOutput "`n--- Interesting Content ---" "Memory"
        $Patterns.Interesting | Select-Object -First 5 | ForEach-Object {
            Write-Host "Line $($_.Line): $($_.Content)" -ForegroundColor Magenta
        }
        
        Write-ColorOutput "`n--- Sample Memory Regions ---" "Memory"
        $Patterns.Regions | Select-Object -First 3 | ForEach-Object {
            Write-Host $_.Substring(0, [Math]::Min(150, $_.Length)) -ForegroundColor Magenta
        }
    }
    
    Write-Host "`n" + ("="*80)
}

function Monitor-DumpParts {
    Write-ColorOutput "Monitoring dump parts directory: $DumpDir" "Header"
    Write-ColorOutput "Max lines per file: $MaxLines" "Summary"
    Write-ColorOutput "Filters: Strings=$FilterStrings, Floats=$FilterFloats`n" "Summary"
    
    if (!(Test-Path $DumpDir)) {
        Write-ColorOutput "Directory not found: $DumpDir" "Error"
        return
    }
    
    # Get existing files
    $processedFiles = @{}
    
    while ($true) {
        $currentFiles = Get-ChildItem -Path $DumpDir -Filter "dump_part_*.txt" -File | Sort-Object Name
        
        foreach ($file in $currentFiles) {
            $lastWrite = $file.LastWriteTime
            
            # Process if new file or file has been updated
            if (!$processedFiles.ContainsKey($file.Name) -or $processedFiles[$file.Name] -lt $lastWrite) {
                
                Write-ColorOutput "`nProcessing: $($file.Name) ($($file.Length) bytes, modified: $lastWrite)" "Header"
                
                $patterns = Parse-DumpFile -FilePath $file.FullName -MaxLines $MaxLines
                Show-Patterns -Patterns $patterns -FileName $file.Name
                
                $processedFiles[$file.Name] = $lastWrite
            }
        }
        
        if (!$Watch) { break }
        
        Write-Host "Waiting for new files or changes... (Ctrl+C to stop)" -ForegroundColor Gray
        Start-Sleep -Seconds 5
    }
}

# Main execution
Monitor-DumpParts