# Packages out\ into dist\InfluShield-<version>-win64.zip.
# Used by "build.bat release" and by the GitHub release workflow, so both
# produce exactly the same archive.
#
# Archive layout:
#   InfluShield-<version>-win64\
#     static\   InfluShield.exe, InfluShield-NoGUI.exe   (runtime linked in)
#     dynamic\  InfluShield.exe, InfluShield-NoGUI.exe   (needs the VC++ redist)
#     LICENSE.txt, README.md, THIRD_PARTY_NOTICES.txt, SHA256SUMS.txt

param(
    [Parameter(Mandatory = $true)][string]$Version
)

$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$out  = Join-Path $root 'out'
$dist = Join-Path $root 'dist'
$name = "InfluShield-$Version-win64"
$dir  = Join-Path $dist $name
$zip  = Join-Path $dist "$name.zip"

$flavours = @('static', 'dynamic')
$exes     = @('InfluShield.exe', 'InfluShield-NoGUI.exe')

# bail out before touching dist\ if something was not built
foreach ($flavour in $flavours) {
    foreach ($exe in $exes) {
        $p = Join-Path $out "$flavour\$exe"
        if (-not (Test-Path $p)) {
            throw "missing build output: out\$flavour\$exe - run 'build.bat all' first"
        }
    }
}

Remove-Item $dir -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force -Path $dir | Out-Null

foreach ($flavour in $flavours) {
    $target = Join-Path $dir $flavour
    New-Item -ItemType Directory -Force -Path $target | Out-Null
    foreach ($exe in $exes) {
        Copy-Item (Join-Path $out "$flavour\$exe") (Join-Path $target $exe)
    }
}

# LICENSE keeps its .txt extension in the archive, the rest stays as is.
Copy-Item (Join-Path $root 'LICENSE') (Join-Path $dir 'LICENSE.txt')
foreach ($f in @('README.md', 'THIRD_PARTY_NOTICES.txt')) {
    Copy-Item (Join-Path $root $f) (Join-Path $dir $f)
}

$sums = foreach ($flavour in $flavours) {
    foreach ($exe in $exes) {
        $rel  = "$flavour/$exe"
        $hash = (Get-FileHash (Join-Path $dir "$flavour\$exe") -Algorithm SHA256).Hash
        "$hash  $rel"
    }
}
$sums | Set-Content -Encoding ascii (Join-Path $dir 'SHA256SUMS.txt')

Remove-Item $zip -Force -ErrorAction SilentlyContinue
Compress-Archive -Path $dir -DestinationPath $zip -Force

Write-Host "DONE: dist\$name.zip"
Get-ChildItem $dir -Recurse -File | Sort-Object FullName | ForEach-Object {
    $rel = $_.FullName.Substring($dir.Length + 1)
    "  {0,-34} {1,8} bytes" -f $rel, $_.Length
}
