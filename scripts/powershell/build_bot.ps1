Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$taskRoot = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\..')).ProviderPath
$taskBuild = Join-Path $taskRoot 'build'
$taskSdk = Join-Path $taskBuild 'wasi-sdk-34.0-x86_64-windows'
$taskArchive = Join-Path $taskBuild 'wasi-sdk.tar.gz'
New-Item -ItemType Directory -Path $taskBuild -Force | Out-Null
if (-not (Test-Path -LiteralPath (Join-Path $taskSdk 'bin\clang++.exe'))) {
    Invoke-WebRequest -Uri 'https://github.com/WebAssembly/wasi-sdk/releases/download/wasi-sdk-34/wasi-sdk-34.0-x86_64-windows.tar.gz' -OutFile $taskArchive
    $taskHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $taskArchive).Hash
    if ($taskHash -ne 'CCCB5C323A9B34F0349A9B09E8804A0A7632C68C3310F4B5F437ED57D7E71D8F') {
        throw 'WASI SDK checksum mismatch'
    }
    & tar -xzf $taskArchive -C $taskBuild
    if ($LASTEXITCODE -ne 0) {
        throw 'WASI SDK extraction failed'
    }
}
Push-Location $taskRoot
try {
    & cmake -S . -B build -A x64
    if ($LASTEXITCODE -ne 0) {
        throw 'CMake configure failed'
    }
    & cmake --build build --config Release --target ShrimpBotCore ShrimpBotWasm
    if ($LASTEXITCODE -ne 0) {
        throw 'Build failed'
    }
} finally {
    Pop-Location
}
