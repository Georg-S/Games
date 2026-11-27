param(
    [ValidateSet("Debug", "Release")]
    [string]$Config = "Debug",
    [string]$User1 = "Alice",
    [string]$Pass1 = "testpass123",
    [string]$User2 = "Bob",
    [string]$Pass2 = "testpass123"
)

$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent $PSScriptRoot
$serverExe = Join-Path $repoRoot "build\server\$Config\GamesServer.exe"
$clientExe = Join-Path $repoRoot "build\client\$Config\GamesClient.exe"

if (-not (Test-Path $serverExe)) {
    throw "GamesServer.exe not found at $serverExe. Build the project ($Config) first."
}
if (-not (Test-Path $clientExe)) {
    throw "GamesClient.exe not found at $clientExe. Build the project ($Config) first."
}

Write-Host "Starting GamesServer ($Config)..."
$serverProc = Start-Process -FilePath $serverExe -WorkingDirectory (Split-Path -Parent $serverExe) -PassThru

Start-Sleep -Milliseconds 600

Write-Host "Starting Client 1 ($User1)..."
$client1 = Start-Process -FilePath $clientExe `
    -WorkingDirectory (Split-Path -Parent $clientExe) `
    -ArgumentList "--auto-login", $User1, $Pass1, "--pos", "40,80" `
    -PassThru

Start-Sleep -Milliseconds 300

Write-Host "Starting Client 2 ($User2)..."
$client2 = Start-Process -FilePath $clientExe `
    -WorkingDirectory (Split-Path -Parent $clientExe) `
    -ArgumentList "--auto-login", $User2, $Pass2, "--pos", "940,80" `
    -PassThru

Write-Host "Session launched: Server PID=$($serverProc.Id), $User1 PID=$($client1.Id), $User2 PID=$($client2.Id)"
