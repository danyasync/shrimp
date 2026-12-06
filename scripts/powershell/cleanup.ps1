Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$taskRoot = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\..')).ProviderPath.TrimEnd('\')
$taskPrefix = $taskRoot + '\'
$taskArtifacts = @(
    'build',
    'server\build',
    'server\node_modules',
    'server\.wrangler',
    'discord_bot\.wrangler',
    '.wrangler',
    'release\packages\_CPack_Packages'
)
$taskRemoved = 0
foreach ($taskRelative in $taskArtifacts) {
    $taskCandidate = [IO.Path]::GetFullPath((Join-Path $taskRoot $taskRelative))
    if (-not $taskCandidate.StartsWith($taskPrefix, [StringComparison]::OrdinalIgnoreCase)) {
        throw "Cleanup target outside project: $taskCandidate"
    }
    if (-not (Test-Path -LiteralPath $taskCandidate)) {
        continue
    }
    $taskResolved = (Resolve-Path -LiteralPath $taskCandidate).ProviderPath
    if (-not $taskResolved.StartsWith($taskPrefix, [StringComparison]::OrdinalIgnoreCase)) {
        throw "Resolved cleanup target outside project: $taskResolved"
    }
    $taskItem = Get-Item -LiteralPath $taskResolved -Force
    if ($taskItem.Attributes -band [IO.FileAttributes]::ReparsePoint) {
        throw "Cleanup refuses reparse point: $taskResolved"
    }
    if ($taskItem.PSIsContainer) {
        $taskChildren = @(Get-ChildItem -LiteralPath $taskResolved -Recurse -Force)
        if ($taskChildren | Where-Object { $_.Attributes -band [IO.FileAttributes]::ReparsePoint }) {
            throw "Cleanup refuses directory containing reparse points: $taskResolved"
        }
        Remove-Item -LiteralPath $taskResolved -Recurse -Force
    } else {
        Remove-Item -LiteralPath $taskResolved -Force
    }
    ++$taskRemoved
}
Write-Output "Cleanup: $taskRemoved known targets removed. Sources, bin, admin and release preserved."
