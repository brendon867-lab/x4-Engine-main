param(
    [string]$PipeName = 'X4_AI_Pipe',
    [int]$TimeoutMs = 2000
)

Add-Type -AssemblyName System.IO.Pipes
Add-Type -AssemblyName System.Text

$fullPipe = "\\.\\pipe\\$PipeName"
Write-Host "Connecting to pipe: $fullPipe (timeout ${TimeoutMs}ms)"

$client = New-Object System.IO.Pipes.NamedPipeClientStream '.' $PipeName ([System.IO.Pipes.PipeDirection]::Out)
try {
    $client.Connect($TimeoutMs)
} catch {
    Write-Host "Failed to connect to pipe: $_"
    exit 2
}
if (-not $client.IsConnected) { Write-Host 'Not connected'; exit 3 }

$json = '{"command":"scan_upgrades"}'
$bytes = [System.Text.Encoding]::UTF8.GetBytes($json)
$len = [BitConverter]::GetBytes([int]$bytes.Length)

# Write little-endian 4-byte length prefix then payload
$stream = New-Object System.IO.BinaryWriter($client)
try {
    $stream.Write($len, 0, 4)
    $stream.Write($bytes, 0, $bytes.Length)
    $stream.Flush()
    Write-Host "Sent scan_upgrades command ($($bytes.Length) bytes)"
} catch {
    Write-Host "Write error: $_"
} finally {
    $stream.Close()
    $client.Close()
}
