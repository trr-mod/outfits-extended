# The version, as the code has it: TRML_VERSION in the loader's common\util.h, the third value of TRML_MOD in a mod's
# src\*.cpp. The DLL's properties (.rc) and README.md must say the same, or this stops.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$found = Get-Item "$root\common\util.h", "$root\src\*.cpp" -ErrorAction Ignore |
    Select-String -Pattern 'TRML_VERSION L"([\d.]+)"', '^TRML_MOD\("[^"]*", "[^"]*", "([\d.]+)"' | Select-Object -First 1
if (-not $found) { throw 'no version: neither TRML_VERSION in common\util.h nor TRML_MOD in src\*.cpp' }
$version = $found.Matches[0].Groups[1].Value
$four = ((($version -split '\.') + 0, 0, 0)[0..3]) -join ','
foreach ($rc in Get-Item "$root\common\version.rc", "$root\src\*.rc" -ErrorAction Ignore) {
    $text = Get-Content $rc -Raw
    if (-not ($text.Contains("`"FileVersion`", `"$version`"") -and $text -match "(?m)^FILEVERSION $four\s*$")) {
        throw "the version is $version in $($found.Filename), but not in $($rc.Name) (FILEVERSION $four and `"FileVersion`")"
    }
}
if (-not (Get-Content "$root\README.md" -Raw).Contains("Version $version.")) {
    throw "the version is $version in $($found.Filename), but README.md does not say `"Version $version.`""
}
return $version
