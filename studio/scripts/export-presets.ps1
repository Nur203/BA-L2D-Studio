param(
  [string]$SourceDir = 'C:\Program Files (x86)\Steam\steamapps\common\wallpaper_engine\projects\myprojects',
  [string]$OutputDir = (Join-Path (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path 'presets'),
  [string[]]$IncludeBgmFolders = @('hinadress', 'subarul2d', 'tsumugi_memorial')
)

$ErrorActionPreference = 'Stop'

if (-not (Test-Path $SourceDir)) {
  throw "SourceDir not found: $SourceDir"
}

if (Test-Path $OutputDir) {
  Remove-Item $OutputDir -Recurse -Force
}
New-Item -ItemType Directory -Path $OutputDir -Force | Out-Null

$allowJsonFiles = @('info.json', 'playRule.json', 'subtitles.json', 'bokeh.json', 'glitter.json')
$includeBgmSet = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
foreach ($f in $IncludeBgmFolders) { [void]$includeBgmSet.Add($f) }

$entries = New-Object System.Collections.Generic.List[object]
$previewCount = 0
$bundledBgmCount = 0

$charDirs = Get-ChildItem -Path $SourceDir -Directory | Sort-Object Name
foreach ($dir in $charDirs) {
  $infoPath = Join-Path $dir.FullName 'info.json'
  if (-not (Test-Path $infoPath)) {
    Write-Host "[SKIP] $($dir.Name) (no info.json)"
    continue
  }

  $info = Get-Content $infoPath -Raw -Encoding UTF8 | ConvertFrom-Json
  $def = $info.default
  if (-not $def) {
    Write-Host "[SKIP] $($dir.Name) (info.json missing 'default')"
    continue
  }

  $charId = ''
  if ($def.sid) { $charId = [string]$def.sid }
  elseif ($def.resourceId) { $charId = [string]$def.resourceId }
  if (-not $charId) {
    $skel = Get-ChildItem -Path $dir.FullName -File -Filter '*.skel' | Select-Object -First 1
    if ($skel) {
      $charId = $skel.BaseName -replace '_home$', ''
    }
  }

  $title = $dir.Name
  $projPath = Join-Path $dir.FullName 'project.json'
  if (Test-Path $projPath) {
    try {
      $proj = Get-Content $projPath -Raw -Encoding UTF8 | ConvertFrom-Json
      if ($proj.title) { $title = [string]$proj.title }
    } catch {}
  }

  $bgmFile = ''
  if ($def.bgm) { $bgmFile = [string]$def.bgm }

  $bgmFilter = ''
  $bgmSource = 'baad'
  $hasBundledBgm = $false

  if ($includeBgmSet.Contains($dir.Name)) {
    $bgmSource = 'preset'
    $bgmFilter = ''
  } elseif ($bgmFile -match '(\d+)') {
    $num = [int]$matches[1]
    if ($num -lt 10) {
      $bgmFilter = ('Theme_{0:D2}.ogg' -f $num)
    } else {
      $bgmFilter = ('Theme_{0}.ogg' -f $num)
    }
    $bgmSource = 'baad'
  } elseif (-not $bgmFile) {
    $bgmSource = 'none'
  } else {
    $bgmFilter = $bgmFile
    $bgmSource = 'baad'
  }

  $destCharDir = Join-Path $OutputDir $dir.Name
  New-Item -ItemType Directory -Path $destCharDir -Force | Out-Null

  foreach ($jf in $allowJsonFiles) {
    $src = Join-Path $dir.FullName $jf
    if (Test-Path $src) {
      Copy-Item -LiteralPath $src -Destination (Join-Path $destCharDir $jf) -Force
    }
  }

  $effectsSrc = Join-Path $dir.FullName 'effects'
  if (Test-Path $effectsSrc) {
    $effectFiles = Get-ChildItem -Path $effectsSrc -File -Filter '*.json'
    if ($effectFiles.Count -gt 0) {
      $effectsDst = Join-Path $destCharDir 'effects'
      New-Item -ItemType Directory -Path $effectsDst -Force | Out-Null
      foreach ($ef in $effectFiles) {
        Copy-Item -LiteralPath $ef.FullName -Destination (Join-Path $effectsDst $ef.Name) -Force
      }
    }
  }

  $masksSrc = Join-Path $dir.FullName 'masks'
  if (Test-Path $masksSrc) {
    $maskFiles = Get-ChildItem -Path $masksSrc -File -Filter '*.png'
    if ($maskFiles.Count -gt 0) {
      $masksDst = Join-Path $destCharDir 'masks'
      New-Item -ItemType Directory -Path $masksDst -Force | Out-Null
      foreach ($mf in $maskFiles) {
        Copy-Item -LiteralPath $mf.FullName -Destination (Join-Path $masksDst $mf.Name) -Force
      }
    }
  }

  $previewFile = ''
  $previewGif = Join-Path $dir.FullName 'preview.gif'
  if (Test-Path $previewGif) {
    Copy-Item -LiteralPath $previewGif -Destination (Join-Path $destCharDir 'preview.gif') -Force
    $previewFile = 'preview.gif'
    $previewCount++
  }

  if ($bgmSource -eq 'preset') {
    $bgmSrcDir = Join-Path $dir.FullName 'bgm'
    if (Test-Path $bgmSrcDir) {
      $bgmFiles = Get-ChildItem -Path $bgmSrcDir -File -Filter '*.ogg'
      if ($bgmFiles.Count -gt 0) {
        $bgmDstDir = Join-Path $destCharDir 'bgm'
        New-Item -ItemType Directory -Path $bgmDstDir -Force | Out-Null
        foreach ($bf in $bgmFiles) {
          Copy-Item -LiteralPath $bf.FullName -Destination (Join-Path $bgmDstDir $bf.Name) -Force
          $hasBundledBgm = $true
          $bundledBgmCount++
        }
      }
    }
  }

  $manifestFiles = New-Object System.Collections.Generic.List[object]
  $destAllFiles = Get-ChildItem -Path $destCharDir -Recurse -File | Sort-Object FullName
  foreach ($df in $destAllFiles) {
    $rel = $df.FullName.Substring($destCharDir.Length).TrimStart('\', '/') -replace '\\', '/'
    $sha = (Get-FileHash -LiteralPath $df.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
    $manifestFiles.Add([PSCustomObject]@{
      path   = $rel
      sha256 = $sha
      size   = [int64]$df.Length
    })
  }

  $entries.Add([PSCustomObject]@{
    id          = $dir.Name
    title       = $title
    charId      = $charId
    folderName  = $dir.Name
    server      = 'japan'
    bgmFile     = $bgmFile
    bgmFilter   = $bgmFilter
    bgmSource   = $bgmSource
    hasPreview  = ($previewFile -ne '')
    hasBgmAsset = $hasBundledBgm
    files       = $manifestFiles
  })
}

$sorted = $entries | Sort-Object title
$indexObj = [PSCustomObject]@{
  version = 2
  count   = $sorted.Count
  presets = $sorted
}

$indexPath = Join-Path $OutputDir 'index.json'
$jsonText = $indexObj | ConvertTo-Json -Depth 6
[System.IO.File]::WriteAllText($indexPath, $jsonText, (New-Object System.Text.UTF8Encoding($false)))

# Safety audit: make sure zero Spine / voice / character texture assets leaked
$forbidden = Get-ChildItem -Path $OutputDir -Recurse -File | Where-Object {
  $_.Extension -in @('.skel', '.atlas') -or
  $_.Name -match '_home.*\.png$' -or
  ($_.FullName -match '\\voice\\')
}
if ($forbidden.Count -gt 0) {
  throw "SAFETY AUDIT FAILED: Forbidden asset(s) detected in presets: $($forbidden.FullName -join ', ')"
}

$totalBytes = (Get-ChildItem -Path $OutputDir -Recurse -File | Measure-Object -Property Length -Sum).Sum
Write-Host ("Exported {0} presets to {1}" -f $sorted.Count, $OutputDir)
Write-Host ("Previews included: {0} | Bundled exception BGMs: {1} | Total size: {2:N2} MB" -f $previewCount, $bundledBgmCount, ($totalBytes / 1MB))
