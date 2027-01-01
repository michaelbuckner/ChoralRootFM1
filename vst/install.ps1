# SPDX-License-Identifier: GPL-3.0-only
param(
    [string]$Bundle = "$PSScriptRoot\..\build\native\ChoralRoot_artefacts\Release\VST3\ChoralRoot.vst3",
    [string]$Folder = "$env:LOCALAPPDATA\Programs\Common\VST3\ChoralRoot"
)
$ErrorActionPreference = 'Stop'
$Bundle = (Resolve-Path -LiteralPath $Bundle).Path
$target = Join-Path $Folder 'ChoralRoot.vst3'
$files = @('Contents\x86_64-win\ChoralRoot.vst3','Contents\Resources\moduleinfo.json')
$cid = 'ABCDEF019182FAEB4368527443724631'
foreach ($path in @($Bundle,$target)) {
    if ((Test-Path -LiteralPath $path) -and
        !((Get-Content -LiteralPath "$path\Contents\Resources\moduleinfo.json" -Raw).Contains($cid))) {
        throw "Unexpected VST3 identity in $path"
    }
}
foreach ($item in $files) {
    $source = Join-Path $Bundle $item
    $dest = Join-Path $target $item
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $dest) | Out-Null
    if (!(Test-Path -LiteralPath $dest) -or (Get-FileHash $source).Hash -ne (Get-FileHash $dest).Hash) {
        Copy-Item -LiteralPath $source -Destination $dest
    }
    if ((Get-FileHash $source).Hash -ne (Get-FileHash $dest).Hash) { throw "Copy failed for $dest" }
}
Write-Output "Verified $target"
