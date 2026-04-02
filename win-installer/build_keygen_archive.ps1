[CmdletBinding()]
param(
    [switch]$SkipBuild
)

$ErrorActionPreference = "Stop"

$repoRoot = Split-Path $PSScriptRoot -Parent
$buildOutputDir = if ($env:APP_OUTPUT_DIR) { $env:APP_OUTPUT_DIR } else { Join-Path $repoRoot "src\build" }
$qtPrefix = if ($env:QT_PREFIX) { $env:QT_PREFIX } else { "C:\Qt\6.10.2\mingw_64" }
$qtBinDir = Join-Path $qtPrefix "bin"
$defaultWindeployQt = Join-Path $qtPrefix "bin\windeployqt.exe"
$outputDir = Join-Path $PSScriptRoot "out"

function Resolve-WindeployQt {
    param([string]$DefaultPath)

    if (Test-Path $DefaultPath) {
        return $DefaultPath
    }

    $resolved = Get-Command windeployqt.exe -ErrorAction SilentlyContinue
    if ($resolved) {
        return $resolved.Source
    }

    throw "windeployqt.exe not found. Set QT_PREFIX or add Qt bin to PATH."
}

function Resolve-QtPaths {
    param([string]$QtBinDir)

    $qtpathsCandidates = @(
        (Join-Path $QtBinDir "qtpaths.exe"),
        (Join-Path $QtBinDir "qtpaths6.exe")
    )

    foreach ($candidate in $qtpathsCandidates) {
        if (Test-Path $candidate) {
            return $candidate
        }
    }

    return $null
}

function Resolve-ReleaseVersion {
    param(
        [string]$RepoRoot,
        [string]$ReferenceExe
    )

    $releaseVersion = $env:RELEASE_VERSION
    if (-not $releaseVersion -and $env:GITHUB_REF_TYPE -eq "tag" -and $env:GITHUB_REF_NAME) {
        $releaseVersion = $env:GITHUB_REF_NAME
    }
    if (-not $releaseVersion -and (Test-Path $ReferenceExe)) {
        $fileVersion = [System.Diagnostics.FileVersionInfo]::GetVersionInfo($ReferenceExe).FileVersion
        if ($fileVersion) {
            $releaseVersion = ($fileVersion -replace '[^0-9\.]+', '-').Trim('-')
        }
    }
    if (-not $releaseVersion) {
        $gitVersion = (git -C $RepoRoot rev-parse --short HEAD 2>$null)
        if ($LASTEXITCODE -eq 0 -and $gitVersion) {
            $releaseVersion = $gitVersion.Trim()
        }
    }
    if (-not $releaseVersion) {
        $releaseVersion = "dev"
    }

    return $releaseVersion
}

function New-KeyGenArchive {
    param(
        [string]$ExecutablePath,
        [string]$ArchiveLabel,
        [string]$DisplayName,
        [string]$ReleaseVersion,
        [string]$StageRoot,
        [string]$OutputDir,
        [string]$WindeployQt,
        [string]$QtPaths
    )

    if (-not (Test-Path $ExecutablePath)) {
        throw "$DisplayName executable not found: $ExecutablePath"
    }

    $archiveRoot = "$ArchiveLabel-$ReleaseVersion-win64-portable"
    $stageDir = Join-Path $StageRoot $archiveRoot
    $archivePath = Join-Path $OutputDir "$archiveRoot.zip"
    $exeName = [System.IO.Path]::GetFileName($ExecutablePath)

    if (Test-Path -LiteralPath $stageDir) {
        Remove-Item -LiteralPath $stageDir -Recurse -Force
    }
    if (Test-Path -LiteralPath $archivePath) {
        Remove-Item -LiteralPath $archivePath -Force
    }

    New-Item -ItemType Directory -Path $stageDir -Force | Out-Null
    Copy-Item -LiteralPath $ExecutablePath -Destination (Join-Path $stageDir $exeName)

    Write-Host "[INFO] Deploy Qt runtime for $DisplayName"
    $deployArgs = @(
        "--release",
        "--compiler-runtime",
        "--no-translations",
        "--no-system-d3d-compiler",
        "--no-system-dxc-compiler",
        "--no-opengl-sw"
    )
    if ($QtPaths) {
        $deployArgs += @("--qtpaths", $QtPaths)
    }
    $deployArgs += @("--dir", $stageDir, (Join-Path $stageDir $exeName))

    & $WindeployQt @deployArgs
    if ($LASTEXITCODE -ne 0) {
        throw "windeployqt failed for $DisplayName with exit code $LASTEXITCODE"
    }

    $readme = @"
$DisplayName portable package
=======================

Version: $ReleaseVersion

Contents:
- $exeName
- required Qt runtime libraries and plugins
- required MinGW runtime libraries

Usage:
1. Extract the archive into a writable folder.
2. Run $exeName.
"@
    [System.IO.File]::WriteAllText((Join-Path $stageDir "README.txt"), $readme, [System.Text.UTF8Encoding]::new($true))

    Compress-Archive -LiteralPath (Join-Path $StageRoot $archiveRoot) -DestinationPath $archivePath -CompressionLevel Optimal

    Write-Host "[OK] $DisplayName archive created:"
    Write-Host "  $archivePath"
}

if (-not $SkipBuild) {
    Write-Host "[INFO] Build Windows release"
    cmd /c "`"$repoRoot\build_release.bat`""
    if ($LASTEXITCODE -ne 0) {
        throw "build_release.bat failed with exit code $LASTEXITCODE"
    }
}

$keygenExe = Join-Path $buildOutputDir "KeyGen.exe"
$keygenTestExe = Join-Path $buildOutputDir "KeyGenTest.exe"
$windeployqt = Resolve-WindeployQt -DefaultPath $defaultWindeployQt
$qtpathsExe = Resolve-QtPaths -QtBinDir $qtBinDir
$releaseVersion = Resolve-ReleaseVersion -RepoRoot $repoRoot -ReferenceExe $keygenExe
if (Test-Path $qtBinDir) {
    $env:PATH = "$qtBinDir;$env:PATH"
}

New-Item -ItemType Directory -Path $outputDir -Force | Out-Null
$stageRoot = Join-Path $outputDir "_stage"
if (Test-Path -LiteralPath $stageRoot) {
    Remove-Item -LiteralPath $stageRoot -Recurse -Force
}
New-Item -ItemType Directory -Path $stageRoot -Force | Out-Null

New-KeyGenArchive `
    -ExecutablePath $keygenExe `
    -ArchiveLabel "KeyGen" `
    -DisplayName "KeyGen" `
    -ReleaseVersion $releaseVersion `
    -StageRoot $stageRoot `
    -OutputDir $outputDir `
    -WindeployQt $windeployqt `
    -QtPaths $qtpathsExe

New-KeyGenArchive `
    -ExecutablePath $keygenTestExe `
    -ArchiveLabel "KeyGenTest" `
    -DisplayName "KeyGenTest" `
    -ReleaseVersion $releaseVersion `
    -StageRoot $stageRoot `
    -OutputDir $outputDir `
    -WindeployQt $windeployqt `
    -QtPaths $qtpathsExe
