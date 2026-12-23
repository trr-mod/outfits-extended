# Downloads the compiler this repository is built with (llvm-mingw: clang, the Windows headers and libraries) into
# .toolchain\. Nothing is installed or registered: delete the folder to remove it.
# The version and the archive's SHA-256 are fixed here, so every machine builds with the same compiler.
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$version = '20261215'
$sha256  = '3a8a99a53ba23f48e8f9c41214e3170a97aeb1b0b7d9dd2eb4e2c514669a2797'
$name    = "llvm-mingw-$version-ucrt-x86_64"
$url     = "https://github.com/mstorsjo/llvm-mingw/releases/download/$version/$name.zip"

$dir = Join-Path (Split-Path $PSScriptRoot) '.toolchain'
$bin = "$dir\$name\bin"
if (Test-Path "$bin\clang++.exe") { return $bin }
# (the one of the loader's repository beside this one will do, and so will the one of the script that called this one)
$near = Join-Path (Split-Path (Split-Path $PSScriptRoot)) "tr-mod-loader\.toolchain\$name\bin"
if (Test-Path "$near\clang++.exe") { return $near }
foreach ($p in $env:PATH -split ';') { if ($p.EndsWith("\$name\bin") -and (Test-Path "$p\clang++.exe")) { return $p } }

New-Item -ItemType Directory -Force $dir | Out-Null
$zip = "$dir\$name.zip"
Write-Host "downloading $name (about 180 MB)..."
Invoke-WebRequest $url -OutFile $zip -UseBasicParsing
$got = (Get-FileHash $zip -Algorithm SHA256).Hash
if ($got -ne $sha256) {
    Remove-Item $zip
    throw "the downloaded compiler does not match its checksum (got $got): not used"
}
Write-Host 'unpacking...'
Add-Type -AssemblyName System.IO.Compression.FileSystem
[IO.Compression.ZipFile]::ExtractToDirectory($zip, $dir)
Remove-Item $zip
return $bin
