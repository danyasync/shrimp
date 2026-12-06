Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$taskRoot = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\..')).ProviderPath
Push-Location -LiteralPath $taskRoot
try {
    cmake -S . -B build -G 'Visual Studio 17 2022' -A x64 -T host=x64 -DCMAKE_CONFIGURATION_TYPES=Release
    if ($LASTEXITCODE -ne 0) {
        throw 'Tools configuration failed'
    }
    cmake --build build --config Release --target ShrimpTools
    if ($LASTEXITCODE -ne 0) {
        throw 'Tools build failed'
    }
    $taskOutput = Join-Path $taskRoot 'admin\tools'
    $taskExe = Join-Path $taskOutput 'SHRIMP TOOLS.exe'
    $taskMetadata = [Diagnostics.FileVersionInfo]::GetVersionInfo($taskExe)
    if ($taskMetadata.ProductName -ne 'SHRIMP TOOLS' -or $taskMetadata.ProductVersion -ne '0.1.0') {
        throw 'Incorrect Tools resources'
    }
    $taskAllowed = @('SHRIMP TOOLS.exe', 'licenses\ImGui.txt', 'licenses\Inter.txt', 'licenses\Lucide.txt')
    foreach ($taskFile in Get-ChildItem -LiteralPath $taskOutput -Recurse -File) {
        if ($taskFile.FullName.Substring($taskOutput.Length + 1) -notin $taskAllowed) {
            throw "Unexpected Tools package file: $($taskFile.Name)"
        }
    }
    $taskArchive = Join-Path $taskRoot 'release\packages\SHRIMP-TOOLS-0.1.0.zip'
    cpack --config (Join-Path $taskRoot 'build\CPackConfig.cmake') -C Release -D CPACK_COMPONENTS_ALL=Tools
    if ($LASTEXITCODE -ne 0) {
        throw 'Tools packaging failed'
    }
} finally {
    Pop-Location
}
& (Join-Path $PSScriptRoot 'cleanup.ps1')
Write-Output "Built SHRIMP TOOLS 0.1.0: $taskExe"
Write-Output "Package: $taskArchive"
