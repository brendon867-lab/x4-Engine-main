#!/usr/bin/env powershell
# Quick analyzer for memory dump parts - focuses on useful patterns

param(
    [string]$DumpDir = "C:\Users\brend\Documents\GitHub\Injector\temp\dump_parts",
    [int]$SampleLines = 500,
    [switch]$StringsOnly,
    [switch]$Watch
)

function Get-MemoryStrings {
    param($FilePath, $MaxLines)
    
    Write-Host "Analyzing: $(Split-Path $FilePath -Leaf)" -ForegroundColor Cyan
    
    $strings = @()
    $floats = @()
    $lineCount = 0
    
    try {
        Get-Content $FilePath -ReadCount 100 | ForEach-Object {
            foreach ($line in $_) {
                $lineCount++
                if ($lineCount -gt $MaxLines) { break }
                
                # Look for ASCII strings
                if ($line -match 'ascii_string.*"value":"([^"]{4,})"') {
                    $value = $Matches[1]
                    if ($value -match '[a-zA-Z]' -and $value.Length -lt 100) {
                        $strings += $value
                    }
                }
                
                # Look for UTF16 strings  
                if ($line -match 'utf16_string.*"value":"([^"]{4,})"') {
                    $value = $Matches[1]
                    if ($value.Length -lt 100) {
                        $strings += $value
                    }
                }
                
                # Look for reasonable float values (coordinates, etc.)
                if (!$StringsOnly -and $line -match 'float_value.*"value":([0-9.-]+)') {
                    $floatValue = [double]$Matches[1]
                    if ([Math]::Abs($floatValue) -gt 0.01 -and [Math]::Abs($floatValue) -lt 100000) {
                        $floats += $floatValue
                    }
                }
                
                # Look for interesting keywords
                if ($line -match '(?i)(ship|station|credit|health|shield|position|player|X4|Foundations|cargo|weapon|engine)') {
                    Write-Host "  Keyword found at line $lineCount" -ForegroundColor Yellow
                }
            }
            if ($lineCount -gt $MaxLines) { break }
        }
    }
    catch {
        Write-Host "Error: $_" -ForegroundColor Red
    }
    
    # Show results
    Write-Host "Lines sampled: $lineCount" -ForegroundColor White
    
    if ($strings.Count -gt 0) {
        Write-Host "`nStrings found ($($strings.Count)):" -ForegroundColor Green
        $strings | Sort-Object -Unique | Select-Object -First 20 | ForEach-Object {
            Write-Host "  $_" -ForegroundColor Green
        }
    }
    
    if (!$StringsOnly -and $floats.Count -gt 0) {
        Write-Host "`nInteresting floats ($($floats.Count)):" -ForegroundColor Yellow
        $floats | Sort-Object | Select-Object -First 15 | ForEach-Object {
            Write-Host "  $_" -ForegroundColor Yellow
        }
    }
    
    Write-Host ("="*60) -ForegroundColor Gray
}

# Main execution
Write-Host "Quick Memory Dump Analyzer" -ForegroundColor Cyan
Write-Host "Directory: $DumpDir" -ForegroundColor White
Write-Host "Sample size: $SampleLines lines per file`n" -ForegroundColor White

if (!(Test-Path $DumpDir)) {
    Write-Host "Directory not found: $DumpDir" -ForegroundColor Red
    exit 1
}

$files = Get-ChildItem -Path $DumpDir -Filter "dump_part_*.txt" -File | Sort-Object Name

if ($files.Count -eq 0) {
    Write-Host "No dump_part_*.txt files found" -ForegroundColor Red
    exit 1
}

do {
    foreach ($file in $files) {
        Get-MemoryStrings -FilePath $file.FullName -MaxLines $SampleLines
    }
    
    if ($Watch) {
        Write-Host "`nWaiting 10 seconds for changes... (Ctrl+C to stop)" -ForegroundColor Gray
        Start-Sleep -Seconds 10
        $files = Get-ChildItem -Path $DumpDir -Filter "dump_part_*.txt" -File | Sort-Object Name
    }
} while ($Watch)

Write-Host "`nAnalysis complete!" -ForegroundColor Cyan