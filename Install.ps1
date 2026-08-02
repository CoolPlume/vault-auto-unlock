[CmdletBinding()]
param(
    [string]$InstallerPath
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

if ($env:OS -ne 'Windows_NT') {
    throw 'Install.ps1 must run on Windows.'
}

$metadataPath = Join-Path $PSScriptRoot 'release\release.json'
if (-not (Test-Path -LiteralPath $metadataPath -PathType Leaf)) {
    throw "Canonical release metadata was not found: $metadataPath"
}
$metadata = Get-Content -Raw -Encoding UTF8 -LiteralPath $metadataPath |
    ConvertFrom-Json
$localAppData = [Environment]::GetFolderPath('LocalApplicationData')
if ([String]::IsNullOrWhiteSpace($InstallerPath)) {
    $releaseDirectory = Join-Path $localAppData 'VaultAutoUnlockDev\release'
    $InstallerPath = Join-Path $releaseDirectory ([string]$metadata.windowsAssetName)
}
$resolvedInstaller = [IO.Path]::GetFullPath($InstallerPath)
if (-not (Test-Path -LiteralPath $resolvedInstaller -PathType Leaf)) {
    throw (
        "Vault Auto Unlock Setup was not found: $resolvedInstaller. " +
        'Build packaging\windows\build_installer.ps1 first or pass -InstallerPath.'
    )
}
if ([IO.Path]::GetFileName($resolvedInstaller) -ne $metadata.windowsAssetName) {
    throw 'Installer filename does not match release/release.json.'
}

Write-Host 'Starting the per-user Vault Auto Unlock installer.'
$process = Start-Process -FilePath $resolvedInstaller -Wait -PassThru
if ($process.ExitCode -ne 0) {
    throw "Installer exited with code $($process.ExitCode)."
}
