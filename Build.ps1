[CmdletBinding()]
param(
    [ValidateSet('Debug', 'Release', 'Both')]
    [string]$Configuration = 'Both',

    [string]$StagingPath,

    [string]$ReleaseTrustEvidencePath,

    [string]$ExpectedPublisherThumbprint,

    [string]$ExpectedPublisherSubject,

    [string[]]$FirstPartyReleaseFile = @('VaultAutoUnlock.exe'),

    [switch]$RequireReleaseTrust,

    [switch]$FreshNuGetCache,

    [switch]$SkipSharedTests
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

if ($env:OS -ne 'Windows_NT') {
    throw 'Build.ps1 is the Windows production build entry point.'
}

$releaseMetadataPath = Join-Path $PSScriptRoot 'release\release.json'
if (-not (Test-Path -LiteralPath $releaseMetadataPath -PathType Leaf)) {
    throw "Canonical release metadata was not found: $releaseMetadataPath"
}
$releaseMetadata = Get-Content -Raw -Encoding UTF8 -LiteralPath $releaseMetadataPath |
    ConvertFrom-Json
$semanticVersionMatch = [regex]::Match(
    [string]$releaseMetadata.semanticVersion,
    '^([0-9]+)\.([0-9]+)\.([0-9]+)$'
)
$parsedBuildSequence = 0
$validBuildSequence = [int]::TryParse(
    [string]$releaseMetadata.buildSequence,
    [ref]$parsedBuildSequence
)
if ($releaseMetadata.productName -ne 'Vault Auto Unlock' -or
    $releaseMetadata.executableName -ne 'VaultAutoUnlock' -or
    -not $semanticVersionMatch.Success -or
    $releaseMetadata.publishDate -notmatch '^[0-9]{8}$' -or
    -not $validBuildSequence -or
    $parsedBuildSequence -lt 0 -or
    $parsedBuildSequence -gt 65535) {
    throw 'release/release.json does not define a valid Vault Auto Unlock Windows release.'
}
$versionMajor = [int]$semanticVersionMatch.Groups[1].Value
$versionMinor = [int]$semanticVersionMatch.Groups[2].Value
$versionPatch = [int]$semanticVersionMatch.Groups[3].Value
$windowsFileVersion = '{0}.{1}.{2}.{3}' -f @(
    $versionMajor,
    $versionMinor,
    $versionPatch,
    $parsedBuildSequence
)
$displayVersion = '{0} ({1})' -f @(
    $releaseMetadata.publishDate,
    $releaseMetadata.semanticVersion
)

$releaseProjectionPath = Join-Path $PSScriptRoot 'release\ReleaseMetadata.props'
if (-not (Test-Path -LiteralPath $releaseProjectionPath -PathType Leaf)) {
    throw "Generated release metadata projection was not found: $releaseProjectionPath"
}
[xml]$releaseProjection = Get-Content -Raw -Encoding UTF8 -LiteralPath `
    $releaseProjectionPath
$expectedProjection = [ordered]@{
    VaultProductName = [string]$releaseMetadata.productName
    VaultExecutableName = [string]$releaseMetadata.executableName
    VaultSemanticVersion = [string]$releaseMetadata.semanticVersion
    VaultDisplayVersion = $displayVersion
    VaultVersionMajor = [string]$versionMajor
    VaultVersionMinor = [string]$versionMinor
    VaultVersionPatch = [string]$versionPatch
    VaultBuildSequence = [string]$parsedBuildSequence
    VaultWindowsFileVersion = $windowsFileVersion
    VaultPublishDate = [string]$releaseMetadata.publishDate
}
foreach ($propertyName in $expectedProjection.Keys) {
    $node = $releaseProjection.SelectSingleNode(
        '/*[local-name()="Project"]/*[local-name()="PropertyGroup"]/' +
        '*[local-name()="' + $propertyName + '"]'
    )
    if ($null -eq $node -or $node.InnerText -ne $expectedProjection[$propertyName]) {
        throw (
            'release/ReleaseMetadata.props is stale. Regenerate it from ' +
            "release/release.json (property: $propertyName)."
        )
    }
}

function Get-FullPath {
    param([Parameter(Mandatory)] [string]$Path)

    return [IO.Path]::GetFullPath($Path).TrimEnd('\', '/')
}

function Assert-TaskPath {
    param(
        [Parameter(Mandatory)] [string]$Path,
        [Parameter(Mandatory)] [string]$Root,
        [Parameter(Mandatory)] [string]$Description
    )

    $resolvedPath = Get-FullPath $Path
    $resolvedRoot = Get-FullPath $Root
    $prefix = $resolvedRoot + [IO.Path]::DirectorySeparatorChar
    if (-not $resolvedPath.StartsWith(
        $prefix,
        [StringComparison]::OrdinalIgnoreCase
    )) {
        throw "$Description must remain under $resolvedRoot. Current value: $resolvedPath"
    }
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

function Invoke-CheckedCommand {
    param(
        [Parameter(Mandatory)] [string]$FilePath,
        [Parameter(Mandatory)] [object[]]$Arguments,
        [Parameter(Mandatory)] [string]$Description
    )

    Write-Host "`n==> $Description"
    & $FilePath @Arguments
    $exitCode = $LASTEXITCODE
    if ($exitCode -ne 0) {
        throw "$Description failed with exit code $exitCode."
    }
}

function Import-VisualStudioEnvironment {
    param([Parameter(Mandatory)] [string]$VisualStudioPath)

    $vsDevCmdPath = Join-Path $VisualStudioPath 'Common7\Tools\VsDevCmd.bat'
    Assert-RequiredFile $vsDevCmdPath 'VsDevCmd.bat'

    $environmentLines = @(
        & $env:ComSpec /d /s /c (
            'call "{0}" -no_logo -arch=x64 -host_arch=x64 >nul && set' -f
                $vsDevCmdPath
        )
    )
    $exitCode = $LASTEXITCODE
    if ($exitCode -ne 0) {
        throw "VsDevCmd.bat failed with exit code $exitCode."
    }

    foreach ($line in $environmentLines) {
        $separator = $line.IndexOf('=')
        if ($separator -le 0) {
            continue
        }

        [Environment]::SetEnvironmentVariable(
            $line.Substring(0, $separator),
            $line.Substring($separator + 1),
            'Process'
        )
    }
}

function Get-PayloadFiles {
    param([Parameter(Mandatory)] [string]$Root)

    return @(
        Get-ChildItem -LiteralPath $Root -File -Recurse |
            Sort-Object FullName
    )
}

$solutionPath = Join-Path $PSScriptRoot 'windows\VaultAutoUnlock.sln'
$projectPath = Join-Path $PSScriptRoot 'windows\VaultAutoUnlock.vcxproj'
$lockFilePath = Join-Path $PSScriptRoot 'windows\packages.lock.json'
$contractTestPath = Join-Path $PSScriptRoot 'tests\windows_msbuild_contract_tests.ps1'
$releaseContractTestPath = Join-Path $PSScriptRoot 'tests\windows_release_trust_contract_tests.ps1'
$releaseAuditPath = Join-Path $PSScriptRoot 'scripts\audit_windows_release.ps1'
Assert-RequiredFile $solutionPath 'Windows solution'
Assert-RequiredFile $projectPath 'Windows production project'
Assert-RequiredFile $lockFilePath 'NuGet lock file'
Assert-RequiredFile $contractTestPath 'Windows MSBuild contract test'
Assert-RequiredFile $releaseContractTestPath 'Windows release trust contract test'
Assert-RequiredFile $releaseAuditPath 'Windows release trust audit script'

$localAppData = [Environment]::GetFolderPath('LocalApplicationData')
if ([String]::IsNullOrWhiteSpace($localAppData)) {
    throw 'LOCALAPPDATA is required for task-specific Windows build outputs.'
}

$developmentRoot = Join-Path $localAppData 'VaultAutoUnlockDev'
$windowsBuildRoot = Join-Path $developmentRoot 'windows-app'
$nugetCache = Join-Path $developmentRoot 'nuget-cache'
$stagingRoot = Join-Path $developmentRoot 'staging'
$cmakeBuildRoot = Join-Path $developmentRoot 'build'
foreach ($path in @(
    $windowsBuildRoot,
    $nugetCache,
    $stagingRoot,
    $cmakeBuildRoot
)) {
    Assert-TaskPath $path $developmentRoot 'Task-specific build path'
}

$generatedManifestDirectory = Join-Path $windowsBuildRoot 'generated'
New-Item -ItemType Directory -Path $generatedManifestDirectory -Force | Out-Null
$generatedManifestPath = Join-Path $generatedManifestDirectory 'app.manifest'
[xml]$generatedManifest = Get-Content -Raw -Encoding UTF8 -LiteralPath (
    Join-Path $PSScriptRoot 'app.manifest'
)
$generatedManifest.assembly.assemblyIdentity.version = $windowsFileVersion
$utf8WithoutBom = New-Object Text.UTF8Encoding($false)
$manifestWriterSettings = New-Object Xml.XmlWriterSettings
$manifestWriterSettings.Encoding = $utf8WithoutBom
$manifestWriterSettings.Indent = $true
$manifestWriter = [Xml.XmlWriter]::Create(
    $generatedManifestPath,
    $manifestWriterSettings
)
try {
    $generatedManifest.Save($manifestWriter)
}
finally {
    $manifestWriter.Dispose()
}

$configurations = if ($Configuration -eq 'Both') {
    @('Debug', 'Release')
}
else {
    @($Configuration)
}
$stagedConfiguration = if ($configurations -contains 'Release') {
    'Release'
}
else {
    'Debug'
}

if ([String]::IsNullOrWhiteSpace($StagingPath)) {
    $StagingPath = Join-Path $stagingRoot $stagedConfiguration
}
$resolvedStagingPath = Get-FullPath $StagingPath
Assert-TaskPath $resolvedStagingPath $stagingRoot 'StagingPath'

if ($RequireReleaseTrust -and $stagedConfiguration -ne 'Release') {
    throw '-RequireReleaseTrust requires Release staging. Use -Configuration Release or Both.'
}
if ($RequireReleaseTrust) {
    throw (
        '-RequireReleaseTrust requests Authenticode enforcement and conflicts with ' +
        "the unsigned $($releaseMetadata.semanticVersion) Windows release contract."
    )
}
if ($RequireReleaseTrust -and
    [String]::IsNullOrWhiteSpace($ExpectedPublisherThumbprint) -and
    [String]::IsNullOrWhiteSpace($ExpectedPublisherSubject)) {
    throw (
        '-RequireReleaseTrust requires -ExpectedPublisherThumbprint or ' +
        '-ExpectedPublisherSubject so the publisher identity is explicit.'
    )
}

$programFilesX86 = [Environment]::GetFolderPath('ProgramFilesX86')
$programFiles = [Environment]::GetFolderPath('ProgramFiles')
$vswhereCandidates = @(
    (Join-Path $programFilesX86 'Microsoft Visual Studio\Installer\vswhere.exe'),
    (Join-Path $programFiles 'Microsoft Visual Studio\Installer\vswhere.exe')
)
$vswherePath = $vswhereCandidates |
    Where-Object { Test-Path -LiteralPath $_ -PathType Leaf } |
    Select-Object -First 1
if (-not $vswherePath) {
    throw 'vswhere.exe was not found. Install Visual Studio Community 2026.'
}

$requiredComponents = @(
    'Microsoft.VisualStudio.Component.VC.Tools.x86.x64',
    'Microsoft.VisualStudio.Component.WindowsAppSdkSupport.Cpp',
    'Microsoft.VisualStudio.Component.NuGet',
    'Microsoft.VisualStudio.Component.Windows11SDK.26100',
    'Microsoft.VisualStudio.Component.VC.CMake.Project'
)
$vswhereArguments = @(
    '-latest',
    '-products', '*',
    '-version', '[17.0,19.0)',
    '-requires'
) + $requiredComponents + @('-property', 'installationPath')
$vswhereOutput = @(& $vswherePath @vswhereArguments)
$vswhereExitCode = $LASTEXITCODE
$visualStudioPath = $vswhereOutput |
    Where-Object { -not [String]::IsNullOrWhiteSpace($_) } |
    Select-Object -First 1
if ($vswhereExitCode -ne 0 -or -not $visualStudioPath) {
    throw (
        'Visual Studio 17 or 18 with C++ tools, C++ WinUI app tools, ' +
        'NuGet, Windows 11 SDK 26100, and CMake tools was not found. ' +
        'Install all five components in Visual Studio Installer.'
    )
}
$visualStudioPath = $visualStudioPath.Trim()

$toolsetCandidates = @(
    @{ Name = 'v145'; Marker = 'VC\Auxiliary\Build\Microsoft.VCToolsVersion.v145.default.txt' },
    @{ Name = 'v143'; Marker = 'VC\Auxiliary\Build\Microsoft.VCToolsVersion.v143.default.txt' }
)
$platformToolset = $toolsetCandidates |
    Where-Object {
        Test-Path -LiteralPath (Join-Path $visualStudioPath $_.Marker) -PathType Leaf
    } |
    Select-Object -First 1
if ($null -eq $platformToolset) {
    throw 'A supported Visual C++ v145 or v143 platform toolset was not found.'
}
$platformToolset = [string]$platformToolset.Name

$msbuildPath = Join-Path $visualStudioPath 'MSBuild\Current\Bin\amd64\MSBuild.exe'
$cmakePath = Join-Path $visualStudioPath (
    'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
)
$ctestPath = Join-Path $visualStudioPath (
    'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\ctest.exe'
)
$ninjaPath = Join-Path $visualStudioPath (
    'Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe'
)
Assert-RequiredFile $msbuildPath '64-bit MSBuild'
Assert-RequiredFile $cmakePath 'Visual Studio CMake'
Assert-RequiredFile $ctestPath 'Visual Studio CTest'
Assert-RequiredFile $ninjaPath 'Visual Studio Ninja'

$sdkVersion = '10.0.26100.0'
$kitsRootProperty = Get-ItemProperty (
    'HKLM:\SOFTWARE\Microsoft\Windows Kits\Installed Roots'
) -ErrorAction Stop
$kitsRoot = $kitsRootProperty.KitsRoot10
$sdkFiles = @(
    (Join-Path $kitsRoot "Include\$sdkVersion\um\Windows.h"),
    (Join-Path $kitsRoot "Lib\$sdkVersion\um\x64\User32.Lib"),
    (Join-Path $kitsRoot "Lib\$sdkVersion\ucrt\x64\ucrt.lib"),
    (Join-Path $kitsRoot "bin\$sdkVersion\x64\rc.exe")
)
foreach ($sdkFile in $sdkFiles) {
    if (-not (Test-Path -LiteralPath $sdkFile -PathType Leaf)) {
        throw (
            "Windows 11 SDK $sdkVersion is incomplete. Missing: $sdkFile. " +
            'Repair the Windows 11 SDK 26100 component in Visual Studio Installer.'
        )
    }
}

Write-Host "Visual Studio: $visualStudioPath"
Write-Host "MSBuild: $((Get-Item $msbuildPath).VersionInfo.FileVersion)"
Write-Host "Windows SDK: $sdkVersion"
Write-Host "Platform toolset: $platformToolset"

Invoke-CheckedCommand `
    -FilePath (Join-Path $PSHOME 'powershell.exe') `
    -Arguments @(
        '-NoLogo',
        '-NoProfile',
        '-NonInteractive',
        '-ExecutionPolicy', 'Bypass',
        '-File', $contractTestPath,
        '-ProjectPath', $projectPath
    ) `
    -Description 'Validate the production MSBuild contract'

Invoke-CheckedCommand `
    -FilePath (Join-Path $PSHOME 'powershell.exe') `
    -Arguments @(
        '-NoLogo',
        '-NoProfile',
        '-NonInteractive',
        '-ExecutionPolicy', 'Bypass',
        '-File', $releaseContractTestPath
    ) `
    -Description 'Validate the Windows release trust contract'

$lockHashBefore = (Get-FileHash -LiteralPath $lockFilePath -Algorithm SHA256).Hash

if ($FreshNuGetCache -and (Test-Path -LiteralPath $nugetCache)) {
    Assert-TaskPath $nugetCache $developmentRoot 'NuGet cache'
    Remove-Item -LiteralPath $nugetCache -Recurse -Force
}
New-Item -ItemType Directory -Path $nugetCache -Force | Out-Null
New-Item -ItemType Directory -Path $windowsBuildRoot -Force | Out-Null

$previousNuGetPackages = [Environment]::GetEnvironmentVariable(
    'NUGET_PACKAGES',
    'Process'
)
[Environment]::SetEnvironmentVariable('NUGET_PACKAGES', $nugetCache, 'Process')
try {
    $commonMsBuildArguments = @(
        '/p:Platform=x64',
        '/p:RestoreLockedMode=true',
        "/p:RestorePackagesPath=$nugetCache",
        "/p:WindowsBuildRoot=$windowsBuildRoot",
        "/p:VaultSemanticVersion=$($releaseMetadata.semanticVersion)",
        "/p:VaultVersionMajor=$versionMajor",
        "/p:VaultVersionMinor=$versionMinor",
        "/p:VaultVersionPatch=$versionPatch",
        "/p:VaultBuildSequence=$parsedBuildSequence",
        "/p:VaultWindowsFileVersion=$windowsFileVersion",
        "/p:VaultPublishDate=$($releaseMetadata.publishDate)",
        "/p:VaultDisplayVersion=$displayVersion",
        "/p:VaultManifestPath=$generatedManifestPath",
        "/p:PlatformToolset=$platformToolset",
        '/m:1',
        '/v:minimal',
        '/nologo'
    )

    Invoke-CheckedCommand `
        -FilePath $msbuildPath `
        -Arguments (@(
            $solutionPath,
            '/t:Restore',
            "/p:Configuration=$stagedConfiguration"
        ) + $commonMsBuildArguments) `
        -Description 'Restore locked Windows NuGet dependencies'

    foreach ($buildConfiguration in $configurations) {
        Invoke-CheckedCommand `
            -FilePath $msbuildPath `
            -Arguments (@(
                $solutionPath,
                '/t:Build',
                "/p:Configuration=$buildConfiguration"
            ) + $commonMsBuildArguments) `
            -Description "Build the x64 $buildConfiguration WinUI application"
    }
}
finally {
    [Environment]::SetEnvironmentVariable(
        'NUGET_PACKAGES',
        $previousNuGetPackages,
        'Process'
    )
}

$lockHashAfter = (Get-FileHash -LiteralPath $lockFilePath -Algorithm SHA256).Hash
if ($lockHashAfter -ne $lockHashBefore) {
    throw 'Locked restore modified windows\packages.lock.json.'
}

if (-not $SkipSharedTests) {
    Import-VisualStudioEnvironment $visualStudioPath

    foreach ($buildConfiguration in $configurations) {
        $configurationName = $buildConfiguration.ToLowerInvariant()
        $testBuildDirectory = Join-Path $cmakeBuildRoot "winui-$configurationName"
        Assert-TaskPath $testBuildDirectory $developmentRoot 'CMake test build path'

        Invoke-CheckedCommand `
            -FilePath $cmakePath `
            -Arguments @(
                '-S', $PSScriptRoot,
                '-B', $testBuildDirectory,
                '-G', 'Ninja',
                "-DCMAKE_BUILD_TYPE=$buildConfiguration",
                '-DBUILD_TESTING=ON',
                '-DOPA_SKIP_CONFIGURE_LAYER_CHECKS=ON',
                '-DCMAKE_CXX_COMPILER=cl.exe',
                '-DCMAKE_RC_COMPILER=rc.exe'
            ) `
            -Description "Configure shared CMake tests ($buildConfiguration)"

        Invoke-CheckedCommand `
            -FilePath $cmakePath `
            -Arguments @(
                '--build', $testBuildDirectory,
                '--parallel', '1'
            ) `
            -Description "Build shared CMake tests ($buildConfiguration)"

        Invoke-CheckedCommand `
            -FilePath $ctestPath `
            -Arguments @(
                '--test-dir', $testBuildDirectory,
                '--output-on-failure',
                '-C', $buildConfiguration
            ) `
            -Description "Run shared CTest suite ($buildConfiguration)"
    }
}

$sourceDirectory = Join-Path $windowsBuildRoot "bin\x64\$stagedConfiguration"
if (-not (Test-Path -LiteralPath $sourceDirectory -PathType Container)) {
    throw "MSBuild output directory was not created: $sourceDirectory"
}

if (Test-Path -LiteralPath $resolvedStagingPath) {
    Assert-TaskPath $resolvedStagingPath $stagingRoot 'StagingPath'
    Remove-Item -LiteralPath $resolvedStagingPath -Recurse -Force
}
New-Item -ItemType Directory -Path $resolvedStagingPath -Force | Out-Null

Write-Host "`n==> Stage the complete self-contained directory"
& robocopy.exe `
    $sourceDirectory `
    $resolvedStagingPath `
    /E `
    /COPY:DAT `
    /DCOPY:DAT `
    /R:2 `
    /W:1 `
    /XF *.exp *.ilk *.lib *.pdb `
    /NFL `
    /NDL `
    /NJH `
    /NJS `
    /NP
$robocopyExitCode = $LASTEXITCODE
if ($robocopyExitCode -gt 7) {
    throw "Staging copy failed with robocopy exit code $robocopyExitCode."
}

$requiredPayload = @(
    'VaultAutoUnlock.exe',
    'VaultAutoUnlock.pri',
    'Microsoft.WindowsAppRuntime.Bootstrap.dll',
    'Microsoft.WindowsAppRuntime.dll',
    'Microsoft.ui.xaml.dll',
    'Microsoft.UI.Xaml.Controls.dll',
    'Microsoft.UI.Xaml.Controls.pri',
    'DWriteCore.dll',
    'CoreMessagingXP.dll'
)
foreach ($requiredFile in $requiredPayload) {
    Assert-RequiredFile `
        (Join-Path $resolvedStagingPath $requiredFile) `
        'Required self-contained payload file'
}

foreach ($forbiddenRuntimeData in @(
    'settings.ini',
    'last-status.txt',
    'plaintext-risk-acknowledged'
)) {
    if (Test-Path -LiteralPath (
        Join-Path $resolvedStagingPath $forbiddenRuntimeData
    )) {
        throw "Staging must not contain runtime data: $forbiddenRuntimeData"
    }
}

$payloadFiles = Get-PayloadFiles $resolvedStagingPath
if ($payloadFiles.Count -eq 0) {
    throw 'Staging produced an empty directory.'
}
if (@($payloadFiles | Where-Object Extension -eq '.dll').Count -eq 0 -or
    @($payloadFiles | Where-Object Extension -eq '.pri').Count -eq 0 -or
    @($payloadFiles | Where-Object Extension -eq '.xbf').Count -eq 0) {
    throw 'Staging is missing DLL, PRI, or compiled XAML payload files.'
}
if ($payloadFiles | Where-Object Extension -in @('.exp', '.ilk', '.lib', '.pdb')) {
    throw 'Staging contains build-only linker or debug files.'
}

$executableFiles = @($payloadFiles | Where-Object Extension -eq '.exe')
$expectedExecutableNames = @('VaultAutoUnlock.exe', 'RestartAgent.exe')
$unexpectedExecutables = @(
    $executableFiles |
        Where-Object { $expectedExecutableNames -notcontains $_.Name }
)
if ($unexpectedExecutables.Count -ne 0 -or
    @($executableFiles | Where-Object Name -eq 'VaultAutoUnlock.exe').Count -ne 1) {
    throw 'Staging must contain one first-party EXE and only allowlisted runtime EXEs.'
}

$applicationVersion = (Get-Item -LiteralPath (
    Join-Path $resolvedStagingPath 'VaultAutoUnlock.exe'
)).VersionInfo
if ($applicationVersion.FileVersion -ne $windowsFileVersion -or
    $applicationVersion.ProductVersion -ne $windowsFileVersion) {
    throw (
        'Staged executable version does not match release/release.json. ' +
        "Expected $windowsFileVersion; got FileVersion " +
        "$($applicationVersion.FileVersion), ProductVersion " +
        "$($applicationVersion.ProductVersion)."
    )
}

$applicationSignature = Get-AuthenticodeSignature -LiteralPath (
    Join-Path $resolvedStagingPath 'VaultAutoUnlock.exe'
)
if ($applicationSignature.Status -ne 'NotSigned') {
    throw (
        "VaultAutoUnlock.exe must be unsigned for the $($releaseMetadata.semanticVersion) release; " +
        "signature status is $($applicationSignature.Status)."
    )
}

$restartAgentPath = Join-Path $resolvedStagingPath 'RestartAgent.exe'
if (Test-Path -LiteralPath $restartAgentPath -PathType Leaf) {
    $signature = Get-AuthenticodeSignature -LiteralPath $restartAgentPath
    if ($signature.Status -ne 'Valid' -or
        $null -eq $signature.SignerCertificate -or
        $signature.SignerCertificate.Subject -notmatch 'Microsoft') {
        throw 'RestartAgent.exe is not a valid Microsoft-signed runtime payload.'
    }
}

$manifestEntries = @(
    foreach ($file in $payloadFiles) {
        [pscustomobject]@{
            path = $file.FullName.Substring(
                $resolvedStagingPath.Length + 1
            ).Replace('\', '/')
            bytes = $file.Length
            sha256 = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash
        }
    }
)
$manifest = [ordered]@{
    schemaVersion = 1
    configuration = $stagedConfiguration
    generatedAtUtc = [DateTime]::UtcNow.ToString('o')
    files = $manifestEntries
}
$manifestPath = Join-Path $resolvedStagingPath 'payload-manifest.json'
$manifest | ConvertTo-Json -Depth 5 |
    Set-Content -LiteralPath $manifestPath -Encoding UTF8

if ([String]::IsNullOrWhiteSpace($ReleaseTrustEvidencePath)) {
    $ReleaseTrustEvidencePath = Join-Path `
        $developmentRoot `
        "evidence\$stagedConfiguration\release-trust-audit.json"
}
$resolvedReleaseTrustEvidencePath = Get-FullPath $ReleaseTrustEvidencePath
Assert-TaskPath `
    $resolvedReleaseTrustEvidencePath `
    $developmentRoot `
    'ReleaseTrustEvidencePath'

Import-VisualStudioEnvironment $visualStudioPath
$releaseAuditArguments = @(
    '-NoLogo',
    '-NoProfile',
    '-NonInteractive',
    '-ExecutionPolicy', 'Bypass',
    '-File', $releaseAuditPath,
    '-StagingPath', $resolvedStagingPath,
    '-EvidencePath', $resolvedReleaseTrustEvidencePath,
    '-SourceManifestPath', (Join-Path $PSScriptRoot 'app.manifest'),
    '-FirstPartyRelativePath'
)
$releaseAuditArguments += $FirstPartyReleaseFile
if (-not [String]::IsNullOrWhiteSpace($ExpectedPublisherThumbprint)) {
    $releaseAuditArguments += @(
        '-ExpectedPublisherThumbprint',
        $ExpectedPublisherThumbprint
    )
}
if (-not [String]::IsNullOrWhiteSpace($ExpectedPublisherSubject)) {
    $releaseAuditArguments += @(
        '-ExpectedPublisherSubject',
        $ExpectedPublisherSubject
    )
}
if ($RequireReleaseTrust) {
    $releaseAuditArguments += '-RequireAuthenticode'
}
Invoke-CheckedCommand `
    -FilePath (Join-Path $PSHOME 'powershell.exe') `
    -Arguments $releaseAuditArguments `
    -Description 'Audit Windows release trust, dependencies, permissions, manifest, and hashes'

$payloadBytes = ($payloadFiles | Measure-Object Length -Sum).Sum
[pscustomobject]@{
    StagingPath = $resolvedStagingPath
    Configurations = $configurations -join ', '
    PayloadFiles = $payloadFiles.Count
    PayloadBytes = $payloadBytes
    Executables = $executableFiles.Count
    FirstPartyExecutables = 1
    ManifestPath = $manifestPath
    ReleaseTrustEvidencePath = $resolvedReleaseTrustEvidencePath
    ReleaseTrustRequired = $RequireReleaseTrust.IsPresent
} | Format-List
