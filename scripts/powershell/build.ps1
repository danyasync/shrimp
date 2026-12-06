Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$taskRoot = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\..')).ProviderPath
Push-Location $taskRoot
try {
    cmake -S . -B build -G 'Visual Studio 17 2022' -A x64 -T host=x64 '-DCMAKE_CONFIGURATION_TYPES=Release'
    if ($LASTEXITCODE -ne 0) {
        throw 'CMake configure failed'
    }
    cmake --build build --config Release
    if ($LASTEXITCODE -ne 0) {
        throw 'Launcher build failed'
    }
    $taskCache = Get-Content -LiteralPath (Join-Path $taskRoot 'build\CMakeCache.txt') -Raw
    $taskMatch = [regex]::Match($taskCache, '(?m)^CMAKE_PROJECT_VERSION:STATIC=(\d+\.\d+\.\d+)\r?$')
    if (-not $taskMatch.Success) {
        throw 'Cannot read the release version'
    }
    $taskVersion = $taskMatch.Groups[1].Value
    $taskOutput = Join-Path $taskRoot "bin\$taskVersion"
    $taskExe = Join-Path $taskOutput 'SHRIMP.exe'
    if (-not (Test-Path -LiteralPath $taskExe -PathType Leaf)) {
        throw 'Launcher output is missing'
    }
    $taskMetadata = [Diagnostics.FileVersionInfo]::GetVersionInfo($taskExe)
    if ($taskMetadata.ProductVersion -ne $taskVersion -or $taskMetadata.ProductName -ne 'SHRIMP') {
        throw 'Launcher version resource is incorrect'
    }
    if (-not (Test-Path -LiteralPath (Join-Path $taskOutput 'RobrunOverlay.dll') -PathType Leaf)) {
        throw 'ROB RUN DLL output is missing'
    }
    if (-not (Test-Path -LiteralPath (Join-Path $taskOutput 'KKYUM.sys') -PathType Leaf)) {
        throw 'Required driver output is missing'
    }
    $taskAllowed = @('SHRIMP.exe', 'RobrunOverlay.dll', 'SentryProxy.dll', 'KKYUM.sys', 'licenses\ImGui.txt', 'licenses\Inter.txt')
    foreach ($taskFile in Get-ChildItem -LiteralPath $taskOutput -Recurse -File) {
        if ($taskFile.FullName.Substring($taskOutput.Length + 1) -notin $taskAllowed) {
            throw "Unexpected client output: $($taskFile.FullName)"
        }
    }
    $taskStandalone = Join-Path $taskRoot 'release\SHRIMP.exe'
    Copy-Item -LiteralPath $taskExe -Destination $taskStandalone -Force
} finally {
    Pop-Location
}
& (Join-Path $PSScriptRoot 'cleanup.ps1')
Write-Output "Built standalone MSVC x64 Release $taskVersion. Start: $taskExe"
Write-Output "Share this single file: $taskStandalone"
