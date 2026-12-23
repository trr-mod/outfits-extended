# Copies the SDK of the loader into sdk\. By default from the loader's repository beside this one.
param([string]$From = "$PSScriptRoot\..\..\tr-mod-loader\sdk")
$ErrorActionPreference = 'Stop'
foreach ($f in 'trml.h', 'trml.hpp') { Copy-Item "$From\$f" "$PSScriptRoot\..\sdk\$f" }
Write-Host "sdk\: $((Select-String -Path "$PSScriptRoot\..\sdk\trml.h" -Pattern '#define TRML_API (\d+)').Matches[0].Value)"
