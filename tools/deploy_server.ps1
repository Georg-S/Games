param(
    [ValidateSet("Debug", "Release")]
    [string]$Config = "Release",
    [string]$BuildDir = ""
)

$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent $PSScriptRoot
if ([string]::IsNullOrWhiteSpace($BuildDir)) {
    $BuildDir = Join-Path $repoRoot "build"
}
$deployDir = Join-Path $BuildDir "deploy\$Config\GamesServer"

if (-not (Test-Path (Join-Path $BuildDir "CMakeCache.txt"))) {
    Write-Host "Configuring CMake in $BuildDir..."
    cmake -S $repoRoot -B $BuildDir
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

Write-Host "Building GamesServer ($Config)..."
cmake --build $BuildDir --target GamesServer --config $Config
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

if (Test-Path $deployDir) {
    Remove-Item -Recurse -Force $deployDir
}

Write-Host "Deploying Server package to $deployDir..."
cmake --install $BuildDir --config $Config --component Server --prefix $deployDir
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "Server deployed successfully: $deployDir"
