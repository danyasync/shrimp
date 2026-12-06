$ErrorActionPreference = 'Stop'
$taskRoot = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\..')).ProviderPath
cmake -S $taskRoot -B (Join-Path $taskRoot 'build') -G 'Visual Studio 17 2022' -A x64 -T host=x64 '-DCMAKE_CONFIGURATION_TYPES=Release'
if ($LASTEXITCODE -ne 0) {
    throw 'Configure failed'
}
cmake --build (Join-Path $taskRoot 'build') --config Release --target StellarAdmin --parallel
if ($LASTEXITCODE -ne 0) {
    throw 'Admin build failed'
}
& (Join-Path $PSScriptRoot 'cleanup.ps1')
Write-Output "Owner tool: $taskRoot\admin\stellar-admin.exe"
