# SPDX-License-Identifier: GPL-3.0-only
# Native PowerShell 7, x64 Visual Studio Build Tools and Python 3.
param([string]$Receiver, [switch]$Install)
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
$root = Split-Path -Parent $PSScriptRoot
Push-Location $root
try {
    $tc = Join-Path $root 'build\toolchain'
    New-Item -ItemType Directory -Path $tc -Force | Out-Null
    function Get-BuildArchive($Name, $Url, $Hash, $Folder) {
        $path = Join-Path $tc "$Name.tgz"
        if (!(Test-Path -LiteralPath $path)) {
            curl.exe -fSL --retry 2 $Url -o "$path.part"
            if ((Get-FileHash -LiteralPath "$path.part").Hash -ne $Hash) { throw "Bad download for $Name" }
            Move-Item -LiteralPath "$path.part" -Destination $path
        }
        if ((Get-FileHash -LiteralPath $path).Hash -ne $Hash) { throw "Check $path before continuing" }
        if (!(Test-Path -LiteralPath (Join-Path $tc $Folder))) { tar.exe -xzf $path -C $tc }
    }
    $juce = '4f43011b96eb0636104cb3e433894cda98243626'
    $sdk = 'wasi-sdk-35.0-x86_64-windows'
    $wabt = 'wabt-1.0.42'
    Get-BuildArchive juce "https://codeload.github.com/juce-framework/JUCE/tar.gz/$juce" 'EFAEEED2CA988D3ADE7B21DD01DCA5C79FD9A2FB5884EA6140B31A7A87E61053' "JUCE-$juce"
    Get-BuildArchive wasi "https://github.com/WebAssembly/wasi-sdk/releases/download/wasi-sdk-35/$sdk.tar.gz" '1b7b1a913800d15a033e70ec0d2ea5809023e683e08d0d57fd88c752545935ab' $sdk
    Get-BuildArchive wabt 'https://github.com/WebAssembly/wabt/releases/download/1.0.42/wabt-1.0.42-windows-x64.tar.gz' '62f1eb2b51aa57cf0f0b8ba333bf2c72a049930aa9c5de01dcad271c4fe48c88' $wabt

    $vswhere = Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio\Installer\vswhere.exe'
    $vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    $cmake = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
    if (!(Test-Path -LiteralPath $cmake)) { $cmake = (Get-Command cmake.exe).Source }
    $env:PYTHONUTF8 = '1'
    $env:PYTHONPATH = Join-Path $root 'build\pytools'
    if (!(Test-Path 'build\pytools\PIL') -or !(Test-Path 'build\pytools\fontTools')) {
        python -m pip install --target build/pytools --only-binary=:all: Pillow==13.0.0 fonttools==4.69.1
    }
    python -c "import sys;sys.path.insert(0,'tools');import build;build.generate()"
    & "$tc\$sdk\bin\clang.exe" --target=wasm32-wasip1 -mexec-model=reactor -O2 -w -std=gnu11 -Itools/emu/wasm/compat -Ibuild/gen -Ifirmware/src -DEMU_WEB '-Wl,--export-dynamic' '-Wl,-z,stack-size=1048576' '-Wl,--initial-memory=16777216' -o build/device.wasm vst/device.c
    & "$tc\$wabt\bin\wasm2c.exe" build/device.wasm --disable-tail-call -n fm -o build/device.c
    & $cmake -S vst -B build/native -A x64
    & $cmake --build build/native --config Release --parallel 4 --target ChoralRoot_VST3 Probe Preview
    $bundle = Join-Path $root 'build\native\ChoralRoot_artefacts\Release\VST3\ChoralRoot.vst3'
    $extra = @()
    if ($Receiver) { $extra += (Resolve-Path -LiteralPath $Receiver).Path }
    & 'build\native\Probe_artefacts\Release\Probe.exe' $bundle @extra
    & 'build\native\Preview_artefacts\Release\Preview.exe'
    if ($Install) { & "$PSScriptRoot\install.ps1" -Bundle $bundle }
    Write-Output "Built $bundle"
} finally {
    Pop-Location
}
