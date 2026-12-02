param(
    [Parameter(Mandatory)] [ValidatePattern('^6\.\d+\.\d+$')] [string] $Version,
    [string] $InstallRoot = 'C:\Qt'
)

$ErrorActionPreference = 'Stop'
$versionId = $Version.Replace('.', '')
$series = "qt6_$versionId"
$repository = "https://download.qt.io/online/qtsdkrepository/windows_x86/desktop/$series/${series}_mingw"
$basePackage = "qt.qt6.$versionId.win64_mingw"
$serialPackage = "qt.qt6.$versionId.addons.qtserialport.win64_mingw"
$packages = @{
    $basePackage = '^(qtbase|qtsvg|x86_64|opengl32sw)-'
    $serialPackage = '^qtserialport-'
}

$sevenZip = (Get-Command 7z -ErrorAction SilentlyContinue).Source
if (-not $sevenZip) { $sevenZip = "$env:ProgramFiles\7-Zip\7z.exe" }
if (-not (Test-Path -LiteralPath $sevenZip)) { throw '7-Zip was not found' }
$tempDir = Join-Path ([IO.Path]::GetTempPath()) ([guid]::NewGuid().ToString())
New-Item -ItemType Directory -Path $tempDir | Out-Null

try {
    $indexContent = & curl.exe --fail --silent --show-error --location --retry 3 "$repository/Updates.xml"
    if ($LASTEXITCODE -ne 0) { throw 'Download failed for Updates.xml' }
    [xml] $index = $indexContent -join "`n"
    foreach ($name in $packages.Keys) {
        $package = $index.Updates.PackageUpdate | Where-Object Name -eq $name
        $archives = $package.Operations.Operation | Where-Object {
            $_.name -eq 'Extract' -and $_.Argument[1] -match $packages[$name]
        }
        if (-not $archives) { throw "Required archives not found in $name" }

        foreach ($archive in $archives) {
            $fileName = $archive.Argument[1]
            $file = Join-Path $tempDir $fileName
            $url = "$repository/$name/$($package.Version)$fileName"
            & curl.exe --fail --silent --show-error --location --retry 3 --output $file $url
            if ($LASTEXITCODE -ne 0) { throw "Download failed for $fileName" }
            $expected = & curl.exe --fail --silent --show-error --location --retry 3 "$url.sha1"
            if ($LASTEXITCODE -ne 0 -or (Get-FileHash -LiteralPath $file -Algorithm SHA1).Hash -ne $expected) {
                throw "Checksum mismatch for $fileName"
            }

            $destination = $archive.Argument[0].Replace('@TargetDir@', $InstallRoot)
            & $sevenZip x -y "-o$destination" $file | Out-Null
            if ($LASTEXITCODE -ne 0) { throw "Extraction failed for $fileName" }
            Remove-Item -LiteralPath $file
        }
    }

    $qtBin = Join-Path $InstallRoot "$Version\mingw_64\bin"
    Set-Content -LiteralPath (Join-Path $qtBin 'qt.conf') -Value '[Paths]', 'Prefix=..' -Encoding ascii
}
finally {
    Get-ChildItem -LiteralPath $tempDir -File | ForEach-Object { [IO.File]::Delete($_.FullName) }
    [IO.Directory]::Delete($tempDir)
}
