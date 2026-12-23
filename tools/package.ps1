# Packs what build.ps1 made into build\<repository>-<version>.zip, and returns its path: dist\ as it is, the README that
# explains how to install it, and the licence. The release on GitHub (.github\workflows\release.yml) offers this file.
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$root = Split-Path $PSScriptRoot
$version = & "$PSScriptRoot\version.ps1"
if (-not (Get-ChildItem "$root\dist" -Recurse -Filter *.dll -ErrorAction Ignore)) { throw 'nothing in dist\: run build.ps1 first' }
New-Item -ItemType Directory -Force "$root\build" | Out-Null
$zip = "$root\build\$(Split-Path $root -Leaf)-$version.zip"
Compress-Archive (Get-Item "$root\dist", "$root\README.md", "$root\LICENSE" -ErrorAction Ignore) $zip -Force
return $zip
