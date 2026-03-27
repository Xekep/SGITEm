[CmdletBinding()]
param(
    [string]$InnoSetupCompiler = "",
    [switch]$SkipBuild
)

$ErrorActionPreference = "Stop"

$repoRoot = Split-Path $PSScriptRoot -Parent
$issPath = Join-Path $PSScriptRoot "setup.iss"
$defaultCompiler = "C:\Program Files (x86)\Inno Setup 6\ISCC.exe"

if (-not (Test-Path $issPath)) {
    throw "Inno Setup script not found: $issPath"
}

if (-not $SkipBuild) {
    Write-Host "[INFO] Build Windows release"
    cmd /c "`"$repoRoot\build_release.bat`""
    if ($LASTEXITCODE -ne 0) {
        throw "build_release.bat failed with exit code $LASTEXITCODE"
    }
}

if (-not $InnoSetupCompiler) {
    if ($env:ISCC_EXE -and (Test-Path $env:ISCC_EXE)) {
        $InnoSetupCompiler = $env:ISCC_EXE
    } elseif (Test-Path $defaultCompiler) {
        $InnoSetupCompiler = $defaultCompiler
    } else {
        $resolved = Get-Command ISCC.exe -ErrorAction SilentlyContinue
        if ($resolved) {
            $InnoSetupCompiler = $resolved.Source
        }
    }
}

if (-not $InnoSetupCompiler -or -not (Test-Path $InnoSetupCompiler)) {
    throw "ISCC.exe not found. Set -InnoSetupCompiler or ISCC_EXE."
}

Write-Host "[INFO] Build installer with $InnoSetupCompiler"
& $InnoSetupCompiler $issPath
if ($LASTEXITCODE -ne 0) {
    throw "ISCC failed with exit code $LASTEXITCODE"
}

$installerPath = Join-Path $PSScriptRoot "Setup SGITEm.exe"
if (Test-Path $installerPath) {
    Write-Host "[OK] Installer created:"
    Write-Host "  $installerPath"
} else {
    Write-Warning "Installer build completed, but output file was not found at $installerPath"
}
