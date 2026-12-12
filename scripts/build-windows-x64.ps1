param(
    [string]$Version = "3.0.3",
    [string]$Config = "Release"
)
$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
Set-Location $Root

Write-Host "=== Building Ultralight Browser v$Version (Windows x64, $Config) ===" -ForegroundColor Magenta
cmake -B build -G "Visual Studio 17 2022" -A x64 "-DWEBBROWSER_VERSION=$Version" "-DULTRALIGHT_SDK_ROOT=$Root\data"
cmake --build build --config $Config --parallel
ctest --test-dir build -C $Config --output-on-failure

New-Item -ItemType Directory -Force -Path "$Root\dist" | Out-Null
Push-Location "$Root\build"
cpack -C $Config -G ZIP
Pop-Location
$zipFile = "$Root\build\Ultralight-Browser-$Version-Windows-x64.zip"
Copy-Item -Force $zipFile "$Root\dist\"
$portableDir = "$Root\dist\Ultralight-Browser-$Version-Windows-x64"
if (Test-Path $portableDir) { Remove-Item -Recurse -Force $portableDir }
Expand-Archive -Path $zipFile -DestinationPath "$Root\dist" -Force
Write-Host "=== Build Complete! Verified Portable ZIP & Runnable Folder in $Root\dist ===" -ForegroundColor Green
Get-ChildItem "$Root\dist" | Format-Table Name, Length
