[CmdletBinding()]
param(
    [switch]$SkipBuild
)

$ErrorActionPreference = "Stop"

$repoRoot = Split-Path $PSScriptRoot -Parent
$buildOutputDir = if ($env:APP_OUTPUT_DIR) { $env:APP_OUTPUT_DIR } else { Join-Path $repoRoot "src\build" }
$qtPrefix = if ($env:QT_PREFIX) { $env:QT_PREFIX } else { "C:\Qt\6.10.2\mingw_64" }
$defaultWindeployQt = Join-Path $qtPrefix "bin\windeployqt.exe"
$outputDir = Join-Path $PSScriptRoot "out"
$keygenExe = Join-Path $buildOutputDir "KeyGen.exe"

if (-not $SkipBuild) {
    Write-Host "[INFO] Build Windows release"
    cmd /c "`"$repoRoot\build_release.bat`""
    if ($LASTEXITCODE -ne 0) {
        throw "build_release.bat failed with exit code $LASTEXITCODE"
    }
}

if (-not (Test-Path $keygenExe)) {
    throw "KeyGen executable not found: $keygenExe"
}

$windeployqt = $null
if (Test-Path $defaultWindeployQt) {
    $windeployqt = $defaultWindeployQt
} else {
    $resolved = Get-Command windeployqt.exe -ErrorAction SilentlyContinue
    if ($resolved) {
        $windeployqt = $resolved.Source
    }
}

if (-not $windeployqt -or -not (Test-Path $windeployqt)) {
    throw "windeployqt.exe not found. Set QT_PREFIX or add Qt bin to PATH."
}

$releaseVersion = $env:RELEASE_VERSION
if (-not $releaseVersion -and $env:GITHUB_REF_TYPE -eq "tag" -and $env:GITHUB_REF_NAME) {
    $releaseVersion = $env:GITHUB_REF_NAME
}
if (-not $releaseVersion) {
    $fileVersion = [System.Diagnostics.FileVersionInfo]::GetVersionInfo($keygenExe).FileVersion
    if ($fileVersion) {
        $releaseVersion = ($fileVersion -replace '[^0-9\.]+', '-').Trim('-')
    }
}
if (-not $releaseVersion) {
    $gitVersion = (git -C $repoRoot rev-parse --short HEAD 2>$null)
    if ($LASTEXITCODE -eq 0 -and $gitVersion) {
        $releaseVersion = $gitVersion.Trim()
    }
}
if (-not $releaseVersion) {
    $releaseVersion = "dev"
}

$archiveRoot = "KeyGen-$releaseVersion-win64-portable"
$stageRoot = Join-Path ([System.IO.Path]::GetTempPath()) "sgitem-keygen-portable"
$stageDir = Join-Path $stageRoot $archiveRoot
$archivePath = Join-Path $outputDir "$archiveRoot.zip"

if (Test-Path $stageDir) {
    Remove-Item $stageDir -Recurse -Force
}
if (Test-Path $archivePath) {
    Remove-Item $archivePath -Force
}

New-Item -ItemType Directory -Path $stageDir -Force | Out-Null
New-Item -ItemType Directory -Path $outputDir -Force | Out-Null

Copy-Item $keygenExe (Join-Path $stageDir "KeyGen.exe")

Write-Host "[INFO] Deploy Qt runtime for KeyGen"
& $windeployqt `
    --release `
    --compiler-runtime `
    --no-translations `
    --no-system-d3d-compiler `
    --no-system-dxc-compiler `
    --no-opengl-sw `
    --dir $stageDir `
    (Join-Path $stageDir "KeyGen.exe")
if ($LASTEXITCODE -ne 0) {
    throw "windeployqt failed with exit code $LASTEXITCODE"
}

$readme = @"
KeyGen portable package
=======================

Version: $releaseVersion

Contents:
- KeyGen.exe
- required Qt runtime libraries and plugins
- required MinGW runtime libraries

Usage:
1. Extract the archive into a writable folder.
2. Run KeyGen.exe.
"@
[System.IO.File]::WriteAllText((Join-Path $stageDir "README.txt"), $readme, [System.Text.UTF8Encoding]::new($true))

Compress-Archive -Path (Join-Path $stageRoot $archiveRoot) -DestinationPath $archivePath -CompressionLevel Optimal

Write-Host "[OK] KeyGen archive created:"
Write-Host "  $archivePath"
