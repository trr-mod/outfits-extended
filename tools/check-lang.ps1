# The files of lang\ belong together and to the code: all have the same texts, each is a text of the code as it is there, what
# is filled in (%d) stays, and what the code asks for with tr("...") is there. Run by build.ps1.
param([string]$Lang, [string[]]$Code)   # the folder of the files, and those with the texts (sources and .rc)
$ErrorActionPreference = 'Stop'
$bad = @()
# The strings of the code, split ones put together, with their escapes read.
$all = ($Code | ForEach-Object { [IO.File]::ReadAllText((Resolve-Path $_).Path) }) -join "`n"
$literal = '"(?:[^"\\\r\n]|\\.)*"'
function Read-Literal([string]$s) {
    $text = -join ([regex]::Matches($s, 'L?"((?:[^"\\\r\n]|\\.)*)"') | ForEach-Object { $_.Groups[1].Value })
    [regex]::Replace($text, '\\(["\\])', '$1')
}
$known = [Collections.Generic.HashSet[string]]::new()
foreach ($m in [regex]::Matches($all, "L?$literal(?:\s*L?$literal)*")) {
    $text = Read-Literal $m.Value
    [void]$known.Add($text)
    [void]$known.Add(($text -split " \(")[0])   # (of why a mod does not run, what is in brackets stays in English)
}
$asked = [regex]::Matches($all, "\btr\(\s*($literal(?:\s*$literal)*)\s*\)") | ForEach-Object { Read-Literal $_.Groups[1].Value }

$first = $null; $firstName = ''
foreach ($f in Get-ChildItem $Lang -Filter *.txt | Sort-Object Name) {
    $keys = [Collections.Generic.HashSet[string]]::new()
    $n = 0
    foreach ($line in [IO.File]::ReadAllLines($f.FullName)) {
        ++$n
        if (-not $line -or $line[0] -eq ';') { continue }
        $cut = $line.IndexOf(' = ')
        if ($cut -lt 1 -or $cut + 3 -ge $line.Length) { $bad += "$($f.Name):${n}: not 'English = translation'"; continue }
        $en = $line.Substring(0, $cut); $said = $line.Substring($cut + 3)
        if (-not $keys.Add($en)) { $bad += "$($f.Name):${n}: twice: $en" }
        if (-not $known.Contains($en)) { $bad += "$($f.Name):${n}: not a text of the code: $en" }
        $a = ([regex]::Matches($en, '%[^ %]') | ForEach-Object Value) -join ' '
        $b = ([regex]::Matches($said, '%[^ %]') | ForEach-Object Value) -join ' '
        if ($a -cne $b) { $bad += "$($f.Name):${n}: '$a' in English, '$b' here: $en" }
    }
    if (-not $first) { $first = $keys; $firstName = $f.Name }
    foreach ($k in $first) { if (-not $keys.Contains($k)) { $bad += "$($f.Name): missing, but in ${firstName}: $k" } }
    foreach ($k in $keys) { if (-not $first.Contains($k)) { $bad += "${firstName}: missing, but in $($f.Name): $k" } }
    foreach ($k in $asked) { if (-not $keys.Contains($k)) { $bad += "$($f.Name): missing: $k" } }
}
if ($bad) { $bad | Select-Object -Unique | ForEach-Object { Write-Host "lang: $_" -ForegroundColor Red }; exit 1 }
exit 0
