[CmdletBinding()]
param(
  [string]$OutDir = "",
  [switch]$SkipNpmInstall,
  [switch]$SkipEngineBuild,
  [switch]$CreateZip,
  [string]$PlayerRepoDir = ""
)

$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"

$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$EngineDir = Join-Path $RepoRoot "engine"
if ([string]::IsNullOrWhiteSpace($OutDir)) {
  $OutDir = Join-Path $RepoRoot "release\Shittim-Chest-Studio-portable"
}

function Invoke-Checked {
  param(
    [Parameter(Mandatory)][string]$Label,
    [Parameter(Mandatory)][scriptblock]$Action
  )
  Write-Host "`n==> $Label" -ForegroundColor Cyan
  $global:LASTEXITCODE = 0
  & $Action
  if ($LASTEXITCODE -ne 0) {
    throw "$Label failed with exit code $LASTEXITCODE"
  }
}

# 1. Build WebGL engine bundles (dist + dist-studio + templates/project.json)
if (-not $SkipEngineBuild) {
  if (-not (Test-Path (Join-Path $EngineDir "package.json"))) {
    throw "Engine package.json not found at $EngineDir"
  }
  Push-Location $EngineDir
  try {
    if (-not $SkipNpmInstall -and -not (Test-Path (Join-Path $EngineDir "node_modules"))) {
      Invoke-Checked "npm ci (engine)" { npm ci }
    }
    Invoke-Checked "npm run build (engine prod dist + validate-dist)" { npm run build }
    Invoke-Checked "npm run build:studio (engine studio dist-studio)" { npm run build:studio }
    Invoke-Checked "npm run build:hybrid (engine hybrid dist-hybrid)" { npm run build:hybrid }
  } finally {
    Pop-Location
  }
}

# 2. Build native C++20 Win32 + WebView2 executable (Release x64 only)
$CmakeCmd = Get-Command cmake -ErrorAction SilentlyContinue
$CmakeExe = if ($CmakeCmd) { $CmakeCmd.Source } else { "C:\Program Files\CMake\bin\cmake.exe" }
if (-not (Test-Path $CmakeExe)) {
  throw "cmake.exe not found in PATH or at $CmakeExe"
}

Push-Location $RepoRoot
try {
  if (-not (Test-Path (Join-Path $RepoRoot "build\CMakeCache.txt"))) {
    Invoke-Checked "cmake --preset release" { & $CmakeExe --preset release }
  }
  Invoke-Checked "cmake --build --preset release (Shittim-Chest-Studio)" {
    & $CmakeExe --build --preset release --target Shittim-Chest-Studio
  }
} finally {
  Pop-Location
}

# 3. Assemble standalone portable release folder (no Node.js / no OneDrive required)
$ExeSrc = Join-Path $RepoRoot "build\Release\Shittim-Chest-Studio.exe"
$DistSrc = Join-Path $EngineDir "dist"
$DistStudioSrc = Join-Path $EngineDir "dist-studio"
$DistHybridSrc = Join-Path $EngineDir "dist-hybrid"
$TemplateSrc = Join-Path $EngineDir "templates\project.json"
$ShittimAssetsSrc = Join-Path $RepoRoot "assets\shittim"
if ([string]::IsNullOrWhiteSpace($PlayerRepoDir)) {
  $MonorepoPlayer = Join-Path (Split-Path $RepoRoot -Parent) "player"
  $PlayerRepoDir = if (Test-Path $MonorepoPlayer) { $MonorepoPlayer } else { Join-Path (Split-Path $RepoRoot -Parent) "BA-L2D-Windows" }
}
$PlayerExeSrc = Join-Path $PlayerRepoDir "build\release\Release\ba_l2d_windows.exe"
$PlayerShadersDir = Join-Path $PlayerRepoDir "shaders"
$PlayerLicenseSrc = Join-Path $PlayerRepoDir "src\third_party\bafx\LICENSE"
$RequiredShaders = @(
  "spine_d3d11.hlsl",
  "postprocess_d3d11.hlsl",
  "bokeh_glitter_d3d11.hlsl",
  "click_fx_d3d11.hlsl"
)

foreach ($req in @($ExeSrc, (Join-Path $DistSrc "index.html"), (Join-Path $DistStudioSrc "index.html"), (Join-Path $DistHybridSrc "hybrid.html"), $TemplateSrc, $PlayerExeSrc, $PlayerLicenseSrc, $ShittimAssetsSrc)) {
  if (-not (Test-Path $req)) {
    throw "Required build artifact missing: $req"
  }
}
foreach ($sh in $RequiredShaders) {
  $shPath = Join-Path $PlayerShadersDir $sh
  if (-not (Test-Path $shPath)) {
    throw "Required player shader missing: $shPath"
  }
}

Write-Host "`n==> Assembling portable release at $OutDir" -ForegroundColor Cyan
if (Test-Path $OutDir) {
  Remove-Item -Path $OutDir -Recurse -Force
}

$OutEngine = Join-Path $OutDir "engine"
$OutDist = Join-Path $OutEngine "dist"
$OutDistStudio = Join-Path $OutEngine "dist-studio"
$OutDistHybrid = Join-Path $OutEngine "dist-hybrid"
$OutTemplates = Join-Path $OutEngine "templates"
New-Item -ItemType Directory -Force -Path $OutDist, $OutDistStudio, $OutDistHybrid, $OutTemplates | Out-Null

Copy-Item -Path $ExeSrc -Destination (Join-Path $OutDir "Shittim-Chest-Studio.exe") -Force
$OutRootShaders = Join-Path $OutDir "shaders"
New-Item -ItemType Directory -Force -Path $OutRootShaders | Out-Null
Copy-Item -Path (Join-Path $PlayerShadersDir "click_fx_d3d11.hlsl") -Destination (Join-Path $OutRootShaders "click_fx_d3d11.hlsl") -Force

foreach ($item in @("index.html", "project.json", "assets", "css", "js")) {
  $p = Join-Path $DistSrc $item
  if (Test-Path $p) {
    Copy-Item -Path $p -Destination (Join-Path $OutDist $item) -Recurse -Force
  }
}

foreach ($item in @("index.html", "assets", "css", "js")) {
  $p = Join-Path $DistStudioSrc $item
  if (Test-Path $p) {
    Copy-Item -Path $p -Destination (Join-Path $OutDistStudio $item) -Recurse -Force
  }
}

foreach ($item in @("hybrid.html", "assets", "css", "js")) {
  $p = Join-Path $DistHybridSrc $item
  if (Test-Path $p) {
    Copy-Item -Path $p -Destination (Join-Path $OutDistHybrid $item) -Recurse -Force
  }
}

Copy-Item -Path $TemplateSrc -Destination (Join-Path $OutTemplates "project.json") -Force
foreach ($tplItem in @("bokeh.json", "glitter.json", "masks")) {
  $tp = Join-Path (Join-Path $EngineDir "templates") $tplItem
  if (Test-Path $tp) {
    Copy-Item -Path $tp -Destination (Join-Path $OutTemplates $tplItem) -Recurse -Force
  }
}

$OutPlayer = Join-Path $OutDir "player"
$OutPlayerShaders = Join-Path $OutPlayer "shaders"
$OutPlayerFonts = Join-Path $OutPlayer "assets\fonts"
New-Item -ItemType Directory -Force -Path $OutPlayerShaders | Out-Null
New-Item -ItemType Directory -Force -Path $OutPlayerFonts | Out-Null
Copy-Item -Path $PlayerExeSrc -Destination (Join-Path $OutPlayer "ba_l2d_windows.exe") -Force
Copy-Item -Path (Join-Path $PlayerShadersDir "*.hlsl") -Destination $OutPlayerShaders -Force
Copy-Item -Path $PlayerLicenseSrc -Destination (Join-Path $OutPlayer "LICENSE") -Force
$PlayerFontSrc = Join-Path (Split-Path -Parent $PlayerShadersDir) "assets\fonts\NotoSans-Medium.ttf"
if (Test-Path $PlayerFontSrc) {
  Copy-Item -Path $PlayerFontSrc -Destination (Join-Path $OutPlayerFonts "NotoSans-Medium.ttf") -Force
}

$OutShittimAssets = Join-Path $OutDir "assets\shittim"
New-Item -ItemType Directory -Force -Path $OutShittimAssets | Out-Null
Copy-Item -Path (Join-Path $ShittimAssetsSrc "*") -Destination $OutShittimAssets -Recurse -Force

$MonorepoRoot = Split-Path -Parent $RepoRoot
$PresetsSrc = Join-Path $MonorepoRoot "presets"
if (-not (Test-Path (Join-Path $PresetsSrc "index.json"))) {
  $PresetsSrc = Join-Path $RepoRoot "presets"
}
if (Test-Path (Join-Path $PresetsSrc "index.json")) {
  $OutPresets = Join-Path $OutDir "presets"
  New-Item -ItemType Directory -Force -Path $OutPresets | Out-Null
  Copy-Item -Path (Join-Path $PresetsSrc "*") -Destination $OutPresets -Recurse -Force
  Write-Host "  Included curated presets from $PresetsSrc" -ForegroundColor Gray
}

if ($CreateZip) {
  $ZipPath = "$OutDir.zip"
  if (Test-Path $ZipPath) { Remove-Item -Path $ZipPath -Force }
  Add-Type -AssemblyName System.IO.Compression.FileSystem
  [System.IO.Compression.ZipFile]::CreateFromDirectory($OutDir, $ZipPath, [System.IO.Compression.CompressionLevel]::Optimal, $false)
  $ZipHash = (Get-FileHash -LiteralPath $ZipPath -Algorithm SHA256).Hash.ToLowerInvariant()
  $ZipName = Split-Path -Leaf $ZipPath
  $ShaPath = "$ZipPath.sha256"
  [System.IO.File]::WriteAllText($ShaPath, "$ZipHash  $ZipName`n", (New-Object System.Text.UTF8Encoding($false)))
  Write-Host "ZIP created: $ZipPath" -ForegroundColor Green
  Write-Host "SHA-256 written: $ShaPath ($ZipHash)" -ForegroundColor Green
}

$files = Get-ChildItem -Path $OutDir -Recurse -File
$totalMb = [Math]::Round((($files | Measure-Object -Property Length -Sum).Sum / 1MB), 2)
Write-Host "`nPortable package ready: $OutDir ($($files.Count) files, $totalMb MB)" -ForegroundColor Green
