[CmdletBinding()]
param(
    [string]$StagingPath,
    [string]$OutputPath,
    [string]$ExpectedPublishDate,
    [string]$PythonPath = 'python',
    [string]$InnoCompilerPath,
    [switch]$SkipApplicationBuild
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

if ($env:OS -ne 'Windows_NT') {
    throw 'packaging/windows/build_installer.ps1 must run on Windows.'
}

function Get-FullPath {
    param([Parameter(Mandatory)] [string]$Path)
    return [IO.Path]::GetFullPath($Path).TrimEnd('\', '/')
}

function Assert-RequiredFile {
    param(
        [Parameter(Mandatory)] [string]$Path,
        [Parameter(Mandatory)] [string]$Description
    )
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        throw "$Description was not found: $Path"
    }
}

function Invoke-Checked {
    param(
        [Parameter(Mandatory)] [string]$FilePath,
        [Parameter(Mandatory)] [object[]]$Arguments,
        [Parameter(Mandatory)] [string]$Description
    )
    & $FilePath @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "$Description failed with exit code $LASTEXITCODE."
    }
}

$repositoryRoot = Get-FullPath (Join-Path $PSScriptRoot '..\..')
$metadataTool = Join-Path $repositoryRoot 'scripts\release_metadata.py'
$metadataPath = Join-Path $repositoryRoot 'release\release.json'
$installerSource = Join-Path $PSScriptRoot 'VaultAutoUnlock.iss'
$contractTest = Join-Path $repositoryRoot 'tests\windows_installer_contract_tests.ps1'
foreach ($required in @($metadataTool, $metadataPath, $installerSource, $contractTest)) {
    Assert-RequiredFile $required 'Windows installer input'
}

$localAppData = [Environment]::GetFolderPath('LocalApplicationData')
if ([String]::IsNullOrWhiteSpace($localAppData)) {
    throw 'LOCALAPPDATA is required for Windows release outputs.'
}
$taskRoot = Join-Path $localAppData 'VaultAutoUnlockDev'
if ([String]::IsNullOrWhiteSpace($StagingPath)) {
    $StagingPath = Join-Path $taskRoot 'staging\Release'
}
if ([String]::IsNullOrWhiteSpace($OutputPath)) {
    $OutputPath = Join-Path $taskRoot 'release'
}
$resolvedStagingPath = Get-FullPath $StagingPath
$resolvedOutputPath = Get-FullPath $OutputPath

$generatedDirectory = Join-Path $taskRoot 'generated\inno'
New-Item -ItemType Directory -Path $generatedDirectory -Force | Out-Null
New-Item -ItemType Directory -Path $resolvedOutputPath -Force | Out-Null
$generatedInclude = Join-Path $generatedDirectory 'release_metadata.generated.issinc'

$metadataArguments = @($metadataTool, '--metadata', $metadataPath, '--json',
    '--write-inno-include', $generatedInclude,
    '--check-msbuild-props', (Join-Path $repositoryRoot 'release\ReleaseMetadata.props'))
if (-not [String]::IsNullOrWhiteSpace($ExpectedPublishDate)) {
    $metadataArguments += @('--expected-publish-date', $ExpectedPublishDate)
}
$metadataJson = & $PythonPath @metadataArguments
if ($LASTEXITCODE -ne 0) {
    throw 'Canonical release metadata validation failed.'
}
$metadata = ($metadataJson -join "`n") | ConvertFrom-Json
if ($metadata.productName -ne 'Vault Auto Unlock' -or
    $metadata.executableName -ne 'VaultAutoUnlock') {
    throw 'Canonical release metadata does not match the Windows product identity.'
}

if (-not $SkipApplicationBuild) {
    $buildArguments = @(
        '-NoLogo', '-NoProfile', '-NonInteractive', '-ExecutionPolicy', 'Bypass',
        '-File', (Join-Path $repositoryRoot 'Build.ps1'),
        '-Configuration', 'Release',
        '-StagingPath', $resolvedStagingPath,
        '-SkipSharedTests'
    )
    Invoke-Checked (Join-Path $PSHOME 'powershell.exe') $buildArguments `
        'Build the self-contained Windows application'
}

$applicationPath = Join-Path $resolvedStagingPath 'VaultAutoUnlock.exe'
Assert-RequiredFile $applicationPath 'Staged VaultAutoUnlock.exe'
foreach ($runtimeData in @(
    'settings.ini',
    'last-status.txt',
    'plaintext-risk-acknowledged'
)) {
    if (Test-Path -LiteralPath (Join-Path $resolvedStagingPath $runtimeData)) {
        throw "Staging contains forbidden runtime data: $runtimeData"
    }
}

$version = (Get-Item -LiteralPath $applicationPath).VersionInfo
if ($version.ProductVersion -ne $metadata.windowsFileVersion -or
    $version.FileVersion -ne $metadata.windowsFileVersion) {
    throw (
        'VaultAutoUnlock.exe version metadata does not match release/release.json. ' +
        "Expected $($metadata.windowsFileVersion); got ProductVersion " +
        "$($version.ProductVersion), FileVersion $($version.FileVersion)."
    )
}

if ([String]::IsNullOrWhiteSpace($InnoCompilerPath)) {
    $programFilesX86 = [Environment]::GetFolderPath('ProgramFilesX86')
    $programFiles = [Environment]::GetFolderPath('ProgramFiles')
    $InnoCompilerPath = @(
        (Join-Path $programFilesX86 'Inno Setup 7\ISCC.exe'),
        (Join-Path $programFiles 'Inno Setup 7\ISCC.exe'),
        (Join-Path $programFilesX86 'Inno Setup 6\ISCC.exe'),
        (Join-Path $programFiles 'Inno Setup 6\ISCC.exe')
    ) | Where-Object { Test-Path -LiteralPath $_ -PathType Leaf } |
        Select-Object -First 1
}
if ([String]::IsNullOrWhiteSpace($InnoCompilerPath)) {
    throw 'Inno Setup compiler ISCC.exe was not found.'
}
Assert-RequiredFile $InnoCompilerPath 'Inno Setup compiler'

$outputBaseFilename = [IO.Path]::GetFileNameWithoutExtension(
    [string]$metadata.windowsAssetName
)
$innoArguments = @(
    "/I$generatedDirectory",
    "/DOpaSourceDir=$resolvedStagingPath",
    "/DOpaOutputDir=$resolvedOutputPath",
    "/DOpaOutputBaseFilename=$outputBaseFilename",
    $installerSource
)
Invoke-Checked $InnoCompilerPath $innoArguments 'Compile the unsigned Inno Setup installer'

$installerPath = Join-Path $resolvedOutputPath ([string]$metadata.windowsAssetName)
Assert-RequiredFile $installerPath 'Compiled Windows installer'
$signature = Get-AuthenticodeSignature -LiteralPath $installerPath
if ($signature.Status -ne 'NotSigned') {
    throw "The Windows installer must be unsigned; signature status is $($signature.Status)."
}

Invoke-Checked (Join-Path $PSHOME 'powershell.exe') @(
    '-NoLogo', '-NoProfile', '-NonInteractive', '-ExecutionPolicy', 'Bypass',
    '-File', $contractTest,
    '-StagingPath', $resolvedStagingPath,
    '-InstallerPath', $installerPath
) 'Validate the Windows installer contract'

$sha256 = (Get-FileHash -LiteralPath $installerPath -Algorithm SHA256).Hash
[pscustomobject]@{
    InstallerPath = $installerPath
    Sha256 = $sha256
    Version = $metadata.semanticVersion
    PublishDate = $metadata.publishDate
    Signed = $false
} | Format-List
