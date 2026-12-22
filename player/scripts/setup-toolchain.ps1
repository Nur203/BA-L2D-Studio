# Installs CMake + Visual Studio 2022 Build Tools (Desktop development with C++) via winget
# Run this script in an elevated PowerShell window if UAC prompts appear.

$ErrorActionPreference = "Stop"

Write-Host "==> Checking winget..." -ForegroundColor Cyan
if (-not (Get-Command winget -ErrorAction SilentlyContinue)) {
    Write-Error "winget not found. Please install App Installer from Microsoft Store."
}

Write-Host "==> Installing CMake..." -ForegroundColor Cyan
winget install -e --id Kitware.CMake --accept-package-agreements --accept-source-agreements

Write-Host "==> Installing Ninja (optional fast build backend)..." -ForegroundColor Cyan
winget install -e --id Ninja-build.Ninja --accept-package-agreements --accept-source-agreements

Write-Host "==> Installing Visual Studio 2022 Build Tools (C++ Desktop workload)..." -ForegroundColor Cyan
winget install -e --id Microsoft.VisualStudio.2022.BuildTools `
    --override "--quiet --wait --norestart --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended" `
    --accept-package-agreements --accept-source-agreements

Write-Host ""
Write-Host "Done! Restart your terminal, then run:" -ForegroundColor Green
Write-Host "  cmake --preset release"
Write-Host "  cmake --build --preset release"
