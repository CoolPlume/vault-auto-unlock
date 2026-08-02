[CmdletBinding()]
param(
    [string]$ProjectPath,
    [string]$PackagePropsPath,
    [string]$LockFilePath
)

$ErrorActionPreference = 'Stop'
$windowsDirectory = Join-Path $PSScriptRoot '..\windows'

if ([String]::IsNullOrWhiteSpace($ProjectPath)) {
    $ProjectPath = Join-Path $windowsDirectory 'VaultAutoUnlock.vcxproj'
}
if ([String]::IsNullOrWhiteSpace($PackagePropsPath)) {
    $PackagePropsPath = Join-Path $windowsDirectory 'Directory.Packages.props'
}
if ([String]::IsNullOrWhiteSpace($LockFilePath)) {
    $LockFilePath = Join-Path $windowsDirectory 'packages.lock.json'
}

function Resolve-RequiredFile {
    param(
        [Parameter(Mandatory)] [string]$Path,
        [Parameter(Mandatory)] [string]$Description
    )

    $resolved = [IO.Path]::GetFullPath($Path)
    if (-not (Test-Path -LiteralPath $resolved -PathType Leaf)) {
        throw "$Description not found: $resolved"
    }
    return $resolved
}

$resolvedProjectPath = Resolve-RequiredFile $ProjectPath 'Windows production project'
$resolvedPackagePropsPath = Resolve-RequiredFile $PackagePropsPath 'Central package version file'
$resolvedLockFilePath = Resolve-RequiredFile $LockFilePath 'NuGet lock file'

[xml]$project = Get-Content -Raw -Encoding UTF8 -LiteralPath $resolvedProjectPath
$namespace = New-Object Xml.XmlNamespaceManager($project.NameTable)
$namespace.AddNamespace('msb', 'http://schemas.microsoft.com/developer/msbuild/2003')

$metadataImports = @(
    $project.SelectNodes('//msb:Import', $namespace) |
        Where-Object { $_.Project -match 'release\\ReleaseMetadata\.props$' }
)
if ($metadataImports.Count -ne 1) {
    throw 'The production project must import the generated release metadata projection.'
}

function Assert-ProjectValue {
    param(
        [Parameter(Mandatory)] [string]$Name,
        [Parameter(Mandatory)] [string]$Expected
    )

    $nodes = @($project.SelectNodes("//msb:$Name", $namespace))
    if ($nodes.Count -eq 0 -or $nodes.InnerText -notcontains $Expected) {
        throw "Expected <$Name>$Expected</$Name> in $resolvedProjectPath"
    }
}

Assert-ProjectValue -Name 'UseWinUI' -Expected 'true'
Assert-ProjectValue -Name 'WindowsPackageType' -Expected 'None'
Assert-ProjectValue -Name 'WindowsAppSDKSelfContained' -Expected 'true'
Assert-ProjectValue -Name 'AppxPackage' -Expected 'false'
Assert-ProjectValue -Name 'ApplicationType' -Expected 'Windows Store'
Assert-ProjectValue -Name 'PlatformToolset' -Expected 'v143'
Assert-ProjectValue -Name 'WindowsTargetPlatformVersion' -Expected '10.0.26100.0'
Assert-ProjectValue -Name 'WindowsTargetPlatformMinVersion' -Expected '10.0.19045.0'
Assert-ProjectValue -Name 'RuntimeIdentifiers' -Expected 'win10-x64'
Assert-ProjectValue -Name 'RestorePackagesWithLockFile' -Expected 'true'
Assert-ProjectValue -Name 'NuGetTargetMoniker' -Expected 'native,Version=v0.0'
Assert-ProjectValue -Name 'SubSystem' -Expected 'Windows'

$configurations = @(
    $project.SelectNodes('//msb:ProjectConfiguration', $namespace) |
        ForEach-Object { $_.Include }
)
$requiredConfigurations = @('Debug|x64', 'Release|x64')
foreach ($required in $requiredConfigurations) {
    if ($configurations -notcontains $required) {
        throw "Missing required project configuration: $required"
    }
}
if ($configurations.Count -ne $requiredConfigurations.Count) {
    throw 'The Windows production project must expose only Debug|x64 and Release|x64.'
}

$definitions = @(
    $project.SelectNodes('//msb:PreprocessorDefinitions', $namespace) |
        ForEach-Object { $_.InnerText }
) -join ';'
$compileDefinitions = @(
    $project.SelectNodes('//msb:ClCompile/msb:PreprocessorDefinitions', $namespace) |
        ForEach-Object { $_.InnerText }
) -join ';'
if ($definitions -notmatch '(^|;)DISABLE_XAML_GENERATED_MAIN(;|$)') {
    throw 'DISABLE_XAML_GENERATED_MAIN is required for one-EXE launch dispatch.'
}
if ($definitions -notmatch '(^|;)OPA_WINUI_HOST(;|$)') {
    throw 'OPA_WINUI_HOST is required to exclude the legacy Windows view.'
}
if ($compileDefinitions -match '\\"' -or
    $compileDefinitions -notmatch 'VAU_DISPLAY_VERSION="\$\(VaultDisplayVersion\)"') {
    throw 'VAU_DISPLAY_VERSION must let MSBuild quote the generated display version.'
}
$resourceMetadataTargets = @(
    $project.SelectNodes(
        '//msb:Target[@Name="GenerateReleaseMetadataResourceHeader"]',
        $namespace
    )
)
if ($resourceMetadataTargets.Count -ne 1 -or
    $resourceMetadataTargets[0].OuterXml -notmatch 'VAU_DISPLAY_VERSION') {
    throw 'ResourceCompile must consume a generated Release Metadata header.'
}

$compileItems = @(
    $project.SelectNodes('//msb:ClCompile[@Include]', $namespace) |
        ForEach-Object { $_.Include.Replace('/', '\').ToLowerInvariant() }
)
$requiredProductionSources = @(
    '..\application\application_core.cpp',
    '..\application\launch\launch_plan.cpp',
    '..\application\settings\settings_codec.cpp',
    '..\application\unlock_service.cpp',
    '..\domain\settings.cpp',
    '..\entrypoints\cli\cli_contract.cpp',
    '..\app\windows\frontend_bridge_windows.cpp',
    '..\management\management_session.cpp',
    '..\management\presentation_model.cpp',
    '..\management\scheduled_management_operation_host.cpp',
    '..\platform\windows\application_services_windows.cpp',
    '..\platform\windows\application_windows.cpp',
    '..\platform\windows\dispatcher_queue_completion_queue.cpp',
    '..\platform\windows\process_verify.cpp',
    '..\platform\windows\secure_storage_windows.cpp',
    '..\platform\windows\settings_windows.cpp',
    '..\platform\windows\startup_windows.cpp',
    '..\platform\windows\windows_compatibility.cpp'
)
foreach ($requiredSource in $requiredProductionSources) {
    if (-not ($compileItems | Where-Object {
        $_.EndsWith($requiredSource, [StringComparison]::OrdinalIgnoreCase)
    })) {
        throw "Production source is not compiled by the WinUI project: $requiredSource"
    }
}
if ($compileItems | Where-Object {
    $_.EndsWith(
        '..\platform\windows\management_window_windows.cpp',
        [StringComparison]::OrdinalIgnoreCase
    )
}) {
    throw 'The WinUI production project must not compile the legacy Management View.'
}

$repositoryRoot = [IO.Path]::GetFullPath((Join-Path $windowsDirectory '..'))
$sharedHeaderDirectories = @('domain', 'application', 'management')
$forbiddenSharedHeaderPattern =
    'winrt[\\/]|Microsoft\.UI|DispatcherQueue|IInspectable|WindowsAppSDK'
foreach ($directory in $sharedHeaderDirectories) {
    $headers = Get-ChildItem `
        -LiteralPath (Join-Path $repositoryRoot $directory) `
        -Recurse `
        -File `
        -Include '*.h', '*.hpp'
    foreach ($header in $headers) {
        $content = Get-Content -Raw -Encoding UTF8 -LiteralPath $header.FullName
        if ($content -match $forbiddenSharedHeaderPattern) {
            throw "Shared header depends on WinRT or Windows App SDK: $($header.FullName)"
        }
    }
}

$packageNodes = @($project.SelectNodes('//msb:PackageReference', $namespace))
$packages = @($packageNodes | ForEach-Object { $_.Include })
$requiredPackages = [ordered]@{
    'Microsoft.WindowsAppSDK' = '2.3.1'
    'Microsoft.Windows.CppWinRT' = '3.0.260715.1'
    'Microsoft.Windows.ImplementationLibrary' = '1.0.260126.7'
    'Microsoft.Windows.SDK.BuildTools' = '10.0.26100.8249'
}
foreach ($required in $requiredPackages.Keys) {
    if ($packages -notcontains $required) {
        throw "Missing required PackageReference: $required"
    }
}
if ($packages.Count -ne $requiredPackages.Count) {
    throw 'The Windows production project contains an unexpected PackageReference.'
}
foreach ($packageNode in $packageNodes) {
    if ($packageNode.HasAttribute('Version') -or $packageNode.SelectSingleNode('msb:Version', $namespace)) {
        throw "PackageReference $($packageNode.Include) must use the central version source."
    }
}

[xml]$packageProps = Get-Content -Raw -Encoding UTF8 -LiteralPath $resolvedPackagePropsPath
$centralVersionNodes = @($packageProps.SelectNodes('//PackageVersion'))
if ($centralVersionNodes.Count -ne $requiredPackages.Count) {
    throw 'Directory.Packages.props must contain exactly the production package versions.'
}
foreach ($required in $requiredPackages.Keys) {
    $matching = @($centralVersionNodes | Where-Object { $_.Include -eq $required })
    if ($matching.Count -ne 1 -or $matching[0].Version -ne $requiredPackages[$required]) {
        throw "Central package version mismatch for $required."
    }
}

$lock = Get-Content -Raw -Encoding UTF8 -LiteralPath $resolvedLockFilePath |
    ConvertFrom-Json
if ($lock.version -ne 2) {
    throw 'NuGet lock file must use format version 2.'
}
$frameworkProperty = $lock.dependencies.PSObject.Properties['native,Version=v0.0']
if ($null -eq $frameworkProperty) {
    throw 'NuGet lock file is missing native,Version=v0.0 dependencies.'
}
$framework = $frameworkProperty.Value
foreach ($required in $requiredPackages.Keys) {
    $lockedProperty = $framework.PSObject.Properties[$required]
    if ($null -eq $lockedProperty) {
        throw "NuGet lock file is missing $required."
    }
    $locked = $lockedProperty.Value
    if ($locked.type -ne 'Direct' -or $locked.resolved -ne $requiredPackages[$required]) {
        throw "NuGet lock mismatch for $required."
    }
}

$hybridCrtImports = @(
    $project.SelectNodes('//msb:Import', $namespace) |
        Where-Object { $_.Project -match 'HybridCRT\.props$' }
)
if ($hybridCrtImports.Count -ne 1) {
    throw 'The Windows production project must import exactly one HybridCRT.props.'
}

$manifests = @($project.SelectNodes('//msb:Manifest', $namespace))
if ($manifests.Count -ne 2 -or
    @($manifests | Where-Object {
        $_.Include -match '\.\.\\app\.manifest$' -and
        $_.Condition -match 'VaultManifestPath'
    }).Count -ne 1 -or
    @($manifests | Where-Object {
        $_.Include -eq '$(VaultManifestPath)' -and
        $_.Condition -match 'VaultManifestPath'
    }).Count -ne 1) {
    throw 'The production app must select the generated release manifest or the repository development manifest.'
}
$resources = @($project.SelectNodes('//msb:ItemGroup/msb:ResourceCompile', $namespace))
if ($resources.Count -ne 1 -or $resources[0].Include -notmatch 'platform\\windows\\app\.rc$') {
    throw 'The production app must compile the existing Windows icon resources.'
}

$buildRoot = @($project.SelectNodes('//msb:WindowsBuildRoot', $namespace))
if ($buildRoot.Count -ne 1 -or $buildRoot[0].InnerText -notmatch '^\$\(LOCALAPPDATA\)') {
    throw 'Windows build outputs must default to the task-specific LOCALAPPDATA root.'
}
$pathValidation = @(
    $project.SelectNodes('//msb:Target[@Name="ValidateLocalBuildPaths"]', $namespace)
)
if ($pathValidation.Count -ne 1) {
    throw 'The production project must validate that generated output stays outside the cloud workspace.'
}

Write-Output 'Windows production MSBuild contract passed.'
