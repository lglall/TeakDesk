# Usage: powershell -ExecutionPolicy Bypass -File scripts\package-windows.ps1
# Prerequisite: cmake --preset release && cmake --build --preset release
$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$qtBin = 'D:\Qt\6.12.1\mingw_64\bin'
$exe = Join-Path $root 'build\release\TeakDesk.exe'
if (-not (Test-Path $exe)) {
    throw "Release build not found: $exe (run 'cmake --build --preset release' first)"
}

$dist = Join-Path $root 'dist\TeakDesk-win64'
if (Test-Path $dist) {
    Remove-Item -Recurse -Force $dist
}
New-Item -ItemType Directory -Force -Path $dist | Out-Null
Copy-Item $exe $dist

$plugins = Join-Path $root 'build\release\plugin-templates'
if (-not (Test-Path $plugins)) {
    throw "Release plugin templates not found: $plugins (run 'cmake --build --preset release' first)"
}
Copy-Item $plugins (Join-Path $dist 'plugin-templates') -Recurse

$src = Join-Path $root 'src'
& (Join-Path $qtBin 'windeployqt.exe') --release --no-translations --qmldir $src (Join-Path $dist 'TeakDesk.exe')
if ($LASTEXITCODE -ne 0) {
    throw "windeployqt failed with exit code $LASTEXITCODE"
}

$files = Get-ChildItem $dist -Recurse -File
$sizeMb = [math]::Round(($files | Measure-Object Length -Sum).Sum / 1MB, 1)
"dist   = $dist"
"files  = $($files.Count)"
"size   = $sizeMb MB"
