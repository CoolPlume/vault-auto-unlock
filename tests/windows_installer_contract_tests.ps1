[CmdletBinding()]
param(
    [string]$RepositoryRoot,
    [string]$StagingPath,
    [string]$InstallerPath
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

if ([String]::IsNullOrWhiteSpace($RepositoryRoot)) {
    $RepositoryRoot = Join-Path $PSScriptRoot '..'
}

$root = [IO.Path]::GetFullPath($RepositoryRoot)
$installerSourcePath = Join-Path $root 'packaging\windows\VaultAutoUnlock.iss'
$installerBuildPath = Join-Path $root 'packaging\windows\build_installer.ps1'
$unsignedNoticePath = Join-Path $root 'packaging\windows\unsigned-notice-zh-Hans.txt'
$projectPath = Join-Path $root 'windows\VaultAutoUnlock.vcxproj'
$metadataPropsPath = Join-Path $root 'release\ReleaseMetadata.props'
$manifestPath = Join-Path $root 'app.manifest'
$resourcePath = Join-Path $root 'platform\windows\app.rc'
$metadataPath = Join-Path $root 'release\release.json'
$buildPath = Join-Path $root 'Build.ps1'
$settingsSourcePath = Join-Path $root 'platform\windows\settings_windows.cpp'
$servicesSourcePath = Join-Path $root 'platform\windows\application_services_windows.cpp'
$secureStorageSourcePath = Join-Path $root 'platform\windows\secure_storage_windows.cpp'
$bridgeSourcePath = Join-Path $root 'app\windows\frontend_bridge_windows.cpp'
$windowSourcePath = Join-Path $root 'windows\app\MainWindow.xaml.cpp'
$windowMarkupPath = Join-Path $root 'windows\app\MainWindow.xaml'
$windowResourcesPath = Join-Path $root 'windows\app\Strings\zh-Hans\Resources.resw'
$installerLanguagePath = Join-Path $root 'packaging\windows\zh-Hans.issinc'
$installerFrameworkLanguagePath = Join-Path $root 'packaging\windows\ChineseSimplified.isl'
foreach ($path in @(
    $installerSourcePath,
    $installerBuildPath,
    $unsignedNoticePath,
    $projectPath,
    $metadataPropsPath,
    $manifestPath,
    $resourcePath,
    $metadataPath,
    $buildPath,
    $settingsSourcePath,
    $servicesSourcePath,
    $secureStorageSourcePath,
    $bridgeSourcePath,
    $windowSourcePath,
    $windowMarkupPath,
    $windowResourcesPath,
    $installerLanguagePath,
    $installerFrameworkLanguagePath
)) {
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
        throw "Windows installer contract input was not found: $path"
    }
}

function Assert-Matches {
    param(
        [Parameter(Mandatory)] [string]$Text,
        [Parameter(Mandatory)] [string]$Pattern,
        [Parameter(Mandatory)] [string]$Description
    )
    if ($Text -notmatch $Pattern) {
        throw "Windows installer contract is missing $Description. Pattern: $Pattern"
    }
}

function Assert-NotMatches {
    param(
        [Parameter(Mandatory)] [string]$Text,
        [Parameter(Mandatory)] [string]$Pattern,
        [Parameter(Mandatory)] [string]$Description
    )
    if ($Text -match $Pattern) {
        throw "Windows installer contract contains forbidden $Description. Pattern: $Pattern"
    }
}

$installer = Get-Content -Raw -Encoding UTF8 -LiteralPath $installerSourcePath
$installerBuild = Get-Content -Raw -Encoding UTF8 -LiteralPath $installerBuildPath
$unsignedNotice = Get-Content -Raw -Encoding UTF8 -LiteralPath $unsignedNoticePath
$resource = Get-Content -Raw -Encoding UTF8 -LiteralPath $resourcePath
$build = Get-Content -Raw -Encoding UTF8 -LiteralPath $buildPath
$settingsSource = Get-Content -Raw -Encoding UTF8 -LiteralPath $settingsSourcePath
$servicesSource = Get-Content -Raw -Encoding UTF8 -LiteralPath $servicesSourcePath
$secureStorageSource = Get-Content -Raw -Encoding UTF8 -LiteralPath $secureStorageSourcePath
$bridgeSource = Get-Content -Raw -Encoding UTF8 -LiteralPath $bridgeSourcePath
$windowSource = Get-Content -Raw -Encoding UTF8 -LiteralPath $windowSourcePath
$windowMarkup = Get-Content -Raw -Encoding UTF8 -LiteralPath $windowMarkupPath
$windowResources = Get-Content -Raw -Encoding UTF8 -LiteralPath $windowResourcesPath
$installerLanguage = Get-Content -Raw -Encoding UTF8 -LiteralPath $installerLanguagePath
$installerFrameworkLanguage = Get-Content -Raw -Encoding UTF8 -LiteralPath $installerFrameworkLanguagePath
$metadataProps = Get-Content -Raw -Encoding UTF8 -LiteralPath $metadataPropsPath
[xml]$project = Get-Content -Raw -Encoding UTF8 -LiteralPath $projectPath
[xml]$manifest = Get-Content -Raw -Encoding UTF8 -LiteralPath $manifestPath
$metadata = Get-Content -Raw -Encoding UTF8 -LiteralPath $metadataPath |
    ConvertFrom-Json
$expectedDisplayVersion = '{0} ({1})' -f @(
    [string]$metadata.publishDate,
    [string]$metadata.semanticVersion
)
$expectedWindowsAssetName = '{0}-Windows-x64-{1}-v{2}-Setup.exe' -f @(
    [string]$metadata.executableName,
    [string]$metadata.publishDate,
    [string]$metadata.semanticVersion
)

Assert-Matches $installer '(?m)^PrivilegesRequired=lowest$' 'per-user privileges'
Assert-Matches $installer '(?m)^ArchitecturesAllowed=x64compatible and not arm64$' 'x64-only architecture gate'
Assert-Matches $installer ([regex]::Escape('DefaultDirName={localappdata}\Programs\{#OpaExecutableName}')) 'LOCALAPPDATA install directory'
Assert-NotMatches $installer '(?im)^PrivilegesRequiredOverridesAllowed=' 'privilege override'
Assert-NotMatches $installer '(?i)commonappdata|commonprograms|commondesktop|programfiles' 'all-users install path'
Assert-Matches $installer '(?m)^SignedUninstaller=no$' 'explicit unsigned uninstaller'
Assert-Matches $installer '(?m)^Name: "zhcn"; MessagesFile: "ChineseSimplified\.isl"$' 'repository-owned Simplified Chinese Inno language resource'
Assert-Matches $installerFrameworkLanguage '(?m)^; \*\*\* Inno Setup version 6\.5\.0\+ Chinese Simplified messages \*\*\*$' 'Inno Setup language resource header'
Assert-NotMatches $installer '(?im)^SignTool=' 'signing tool configuration'
Assert-Matches $installer '(?m)^MinVersion=10\.0\.19045$' 'Windows 10 22H2 minimum'
Assert-Matches $installer 'GetWindowsVersionEx\(Version\);' 'Inno Windows version procedure call'
Assert-NotMatches $installer 'if\s+not\s+GetWindowsVersionEx' 'Boolean use of the Inno Windows version procedure'
Assert-Matches $installer 'Version\.Build < 19045' 'installer unsupported-version gate'
Assert-Matches $installer 'Version\.Build < 26200' 'installer advisory-version gate'
Assert-Matches $installer "CompareSemanticVersions[\s\S]+CustomMessage\('DowngradeBlocked'\)" 'downgrade refusal flow'
Assert-Matches $installer (
    '(?s)#if\s+Ver\s*>=\s*EncodeVer\(6,\s*6,\s*0\)\s+' +
    'ChoiceForm := CreateCustomForm\(ScaleX\(520\), ScaleY\(190\), False, False\);\s+' +
    '#else\s+ChoiceForm := CreateCustomForm\(\);\s+' +
    'ChoiceForm\.ClientWidth := ScaleX\(520\);\s+' +
    'ChoiceForm\.ClientHeight := ScaleY\(190\);\s+#endif'
) 'Inno 6.6+ and legacy Inno 6 custom-form compatibility'
Assert-Matches $installerLanguage '(?m)^zhcn\.DowngradeBlocked=.*\u4E0D\u652F\u6301\u539F\u4F4D\u964D\u7EA7' 'localized downgrade refusal text'
Assert-Matches $installer ([regex]::Escape('#include "zh-Hans.issinc"')) 'product-owned Inno zh-Hans resource include'
Assert-Matches $installer 'CustomMessage\(' 'localized Inno custom-message lookup'
Assert-Matches $installerLanguage '(?m)^zhcn\.DesktopShortcut=' 'localized desktop shortcut text'
Assert-Matches $installerLanguage '(?m)^#define OpaInstallerDescription ' 'localized installer version description'
Assert-Matches $installerLanguage '(?m)^zhcn\.Cancel=' 'localized uninstall cancel text'
Assert-Matches $installer 'VersionInfoDescription=\{#OpaInstallerDescription\}' 'localized installer version description use'
Assert-NotMatches $installer '[\u4E00-\u9FA5]' 'hard-coded product text outside the Inno language resource'
Assert-Matches $installer 'Name: "desktopicon"[^\r\n]+Flags: checkedonce' 'desktop shortcut checked by default'
Assert-Matches $installer 'Flags: nowait postinstall skipifsilent unchecked' 'finish launch unchecked by default'
Assert-Matches $installer ([regex]::Escape('Name: "{group}\{#OpaProductName}"')) 'Start menu shortcut'
Assert-Matches $installer 'RemoveKnownDataCheckBox\.Checked := True' 'default-remove uninstall choice'
foreach ($startupFlag in @('LoginUnlock', 'ResidentStartup')) {
    Assert-Matches $installer ([regex]::Escape(
        "SetIniString('Startup', '$startupFlag', 'false', SettingsPath)"
    )) "retained-data startup reset for $startupFlag"
}
Assert-Matches $installer (
    '(?s)if \(CurUninstallStep = usUninstall\) then\s+' +
    'begin\s+if RemoveKnownDataOnUninstall then\s+' +
    'begin\s+DeleteKnownUserData\(\);\s+end\s+' +
    'else if not ClearSavedStartupFlags\(\) then\s+' +
    'begin[\s\S]+Abort;'
) 'retained-data startup reset before uninstall continues'
Assert-Matches $installerLanguage '(?m)^zhcn\.StartupResetFailed=' 'localized startup-reset failure text'
foreach ($knownData in @(
    'settings.ini',
    'last-status.txt',
    'plaintext-risk-acknowledged'
)) {
    Assert-Matches $installer ([regex]::Escape("DeleteFile(ExpandConstant('{app}\$knownData'))")) "known-data deletion for $knownData"
    Assert-Matches $installer ([regex]::Escape($knownData)) "payload exclusion for $knownData"
}
Assert-NotMatches $installer '(?i)DelTree|RemoveDir|\[UninstallDelete\]' 'recursive or unconditional user-data deletion'
Assert-Matches $unsignedNotice 'Smart App Control[\s\S]+\u4E0D\u63D0\u4F9B\u5355\u5E94\u7528\u653E\u884C' 'Smart App Control limitation notice'
Assert-Matches $unsignedNotice 'SHA-256' 'checksum verification notice'
Assert-Matches $unsignedNotice '\u7EDD\u4E0D\u4F1A\u81EA\u52A8\u5173\u95ED\u6216\u4FEE\u6539 Windows \u5B89\u5168\u529F\u80FD' 'security-setting non-interference notice'

$msbuildNamespace = New-Object Xml.XmlNamespaceManager($project.NameTable)
$msbuildNamespace.AddNamespace('msb', 'http://schemas.microsoft.com/developer/msbuild/2003')
function Project-Value([string]$Name) {
    return @($project.SelectNodes("//msb:$Name", $msbuildNamespace) |
        ForEach-Object { $_.InnerText })
}
$projectIdentityExpression = '$(VaultExecutableName)'
if ((Project-Value 'TargetName') -notcontains $projectIdentityExpression -or
    (Project-Value 'ProjectName') -notcontains $projectIdentityExpression -or
    (Project-Value 'RootNamespace') -notcontains $projectIdentityExpression) {
    throw 'The WinUI project does not consume the generated executable identity.'
}
Assert-Matches $metadataProps (
    [regex]::Escape(
        "<VaultExecutableName>$($metadata.executableName)</VaultExecutableName>"
    )
) 'generated VaultAutoUnlock executable identity'
if ((Project-Value 'DefaultLanguage') -notcontains 'zh-Hans') {
    throw 'The first Windows release must default to zh-Hans resources.'
}
$configurations = @($project.SelectNodes('//msb:ProjectConfiguration', $msbuildNamespace) |
    ForEach-Object { $_.Include })
if ($configurations.Count -ne 2 -or
    $configurations -notcontains 'Debug|x64' -or
    $configurations -notcontains 'Release|x64') {
    throw 'The shipped Windows project must expose x64 Debug and Release only.'
}
$priResources = @($project.SelectNodes('//msb:PRIResource', $msbuildNamespace) |
    ForEach-Object { $_.Include })
if ($priResources -notcontains 'app\Strings\zh-Hans\Resources.resw') {
    throw 'The WinUI project is missing the zh-Hans .resw infrastructure.'
}
Assert-Matches $windowResources 'name="Error\.CredentialRiskAcknowledgementRequired"' 'credential-risk resource text'
Assert-Matches $windowSource 'Microsoft::Windows::ApplicationModel::Resources::ResourceLoader\{\}' 'MRT Core ResourceLoader boundary'
Assert-Matches $windowSource "std::replace\(resourceId\.begin\(\), resourceId\.end\(\), L'\.', L'/'\)" 'PRI resource-path conversion'
Assert-NotMatches $windowSource 'winrt::Windows::ApplicationModel::Resources::ResourceLoader' 'legacy system ResourceLoader boundary'
Assert-Matches $windowSource 'DiagnosticsVersionValue\(\)\.Text\(DisplayVersion\(\)\)' 'About/version surface uses generated display version'
Assert-Matches $windowSource 'VAU_DISPLAY_VERSION' 'MSBuild-injected display version'
Assert-Matches $windowMarkup 'x:Uid="DiagnosticsVersionLabel"' 'resource-bound About/version label'
Assert-Matches $windowResources 'name="DiagnosticsVersionLabel\.Text"' 'localized About/version label'
Assert-Matches ((Project-Value 'PreprocessorDefinitions') -join ';') 'VAU_DISPLAY_VERSION=.*\$\(VaultDisplayVersion\)' 'canonical version display macro'
Assert-Matches $metadataProps (
    [regex]::Escape("<VaultDisplayVersion>$expectedDisplayVersion</VaultDisplayVersion>")
) 'generated canonical display version projection'
Assert-Matches $project.OuterXml ([regex]::Escape('release\ReleaseMetadata.props')) 'generated MSBuild metadata import'
if ((Project-Value 'VaultSemanticVersion') -contains ([string]$metadata.semanticVersion)) {
    throw 'The WinUI project contains an independent semantic-version default.'
}

$assemblyIdentity = $manifest.assembly.assemblyIdentity
if ($assemblyIdentity.name -ne 'Local.VaultAutoUnlock' -or
    $assemblyIdentity.processorArchitecture -ne 'amd64') {
    throw 'app.manifest does not use the VaultAutoUnlock amd64 identity.'
}
$versionParts = $metadata.semanticVersion -split '\.'
$expectedFileVersion = '{0}.{1}.{2}.{3}' -f @(
    $versionParts[0],
    $versionParts[1],
    $versionParts[2],
    $metadata.buildSequence
)
Assert-Matches $metadataProps (
    [regex]::Escape("<VaultSemanticVersion>$($metadata.semanticVersion)</VaultSemanticVersion>")
) 'generated canonical semantic version projection'
Assert-Matches $metadataProps (
    [regex]::Escape("<VaultWindowsFileVersion>$expectedFileVersion</VaultWindowsFileVersion>")
) 'generated canonical Windows file version projection'
Assert-Matches $metadataProps (
    [regex]::Escape("<VaultPublishDate>$($metadata.publishDate)</VaultPublishDate>")
) 'generated canonical publish-date projection'
Assert-Matches $build ([regex]::Escape('$generatedManifest.assembly.assemblyIdentity.version = $windowsFileVersion')) 'generated manifest version from canonical metadata'
Assert-Matches $build '/p:VaultManifestPath=' 'generated manifest forwarding to MSBuild'

foreach ($resourceRequirement in @(
    'VAU_PRODUCT_NAME',
    'VAU_EXECUTABLE_NAME',
    'VAU_VERSION_MAJOR',
    'VAU_VERSION_MINOR',
    'VAU_VERSION_PATCH',
    'VAU_BUILD_SEQUENCE',
    'VAU_WINDOWS_FILE_VERSION',
    'VAU_SEMANTIC_VERSION',
    'VAU_DISPLAY_VERSION'
)) {
    Assert-Matches $resource ([regex]::Escape($resourceRequirement)) "version resource field $resourceRequirement"
}
Assert-NotMatches $resource '(?i)CompanyName|LegalCopyright' 'public author or company metadata'
Assert-Matches $build 'release\\release\.json' 'canonical metadata consumption in Build.ps1'
Assert-Matches $build 'release\\ReleaseMetadata\.props[\s\S]+is stale' 'generated metadata projection validation'
Assert-Matches $build '/p:VaultSemanticVersion=' 'semantic version forwarding to MSBuild'
Assert-Matches $build '/p:VaultDisplayVersion=' 'display version forwarding to MSBuild'
Assert-Matches $build '\$releaseMetadata\.semanticVersion\) Windows release contract' 'metadata-derived unsigned release contract message'
Assert-Matches $build '\$releaseMetadata\.semanticVersion\) release;' 'metadata-derived unsigned executable message'
Assert-NotMatches $build 'unsigned 1\.0\.0' 'hard-coded unsigned release version'
Assert-Matches $build 'Get-AuthenticodeSignature[\s\S]+VaultAutoUnlock\.exe[\s\S]+NotSigned' 'unsigned application assertion'
Assert-Matches $installerBuild 'release_metadata\.py' 'canonical metadata renderer consumption'
Assert-Matches $installerBuild 'windowsAssetName' 'canonical Windows asset naming'
Assert-Matches $installerBuild 'Get-AuthenticodeSignature[\s\S]+NotSigned' 'unsigned installer assertion'
Assert-Matches $settingsSource 'settings\.plaintextRiskAcknowledged\s*=\s*[\s\S]*IsPlaintextRiskAcknowledged' 'marker-derived runtime settings flag'
Assert-Matches $settingsSource 'SettingsFormatVersion[\s\S]+kCurrentSettingsFormatVersion' 'future settings write guard'
Assert-Matches $servicesSource 'WindowsOperationGate::tryAcquire[\s\S]+CredentialRiskAcknowledgementRequired' 'unlock operation marker gate'
Assert-Matches $secureStorageSource 'CredentialExists\(\)[\s\S]+IsPlaintextRiskAcknowledged' 'credential-existence marker gate'
Assert-Matches $secureStorageSource 'LoadCredential[\s\S]+IsPlaintextRiskAcknowledged' 'credential-load marker gate'
Assert-Matches $bridgeSource 'acknowledgePlaintextRisk[\s\S]+plaintextRiskAcknowledged\s*=\s*true' 'live draft acknowledgement update'
Assert-Matches $windowSource 'ConfirmPlaintextRiskIfNeeded[\s\S]+RecordPlaintextRiskAcknowledgement' 'blocking plaintext-risk confirmation'

$secretPattern = '(?i)-----BEGIN (?:RSA |EC |OPENSSH )?PRIVATE KEY-----|github_pat_[A-Za-z0-9_]+|ghp_[A-Za-z0-9]{20,}|AKIA[0-9A-Z]{16}|(?m)^\s*(?:token|secret|password)\s*=\s*[^\s;]+'
foreach ($packagingPath in @($installerSourcePath, $installerBuildPath, $unsignedNoticePath)) {
    $content = Get-Content -Raw -Encoding UTF8 -LiteralPath $packagingPath
    Assert-NotMatches $content $secretPattern "secret-like material in $packagingPath"
}

if (-not [String]::IsNullOrWhiteSpace($StagingPath)) {
    $resolvedStaging = [IO.Path]::GetFullPath($StagingPath)
    if (-not (Test-Path -LiteralPath $resolvedStaging -PathType Container)) {
        throw "StagingPath was not found: $resolvedStaging"
    }
    $stagedFiles = @(Get-ChildItem -LiteralPath $resolvedStaging -Recurse -Force -File)
    foreach ($runtimeData in @(
        'settings.ini',
        'last-status.txt',
        'plaintext-risk-acknowledged'
    )) {
        if ($stagedFiles | Where-Object Name -IEq $runtimeData) {
            throw "Staging contains forbidden runtime data: $runtimeData"
        }
    }
    $firstPartyExecutables = @($stagedFiles |
        Where-Object { $_.DirectoryName -eq $resolvedStaging -and
            $_.Name -ieq 'VaultAutoUnlock.exe' })
    if ($firstPartyExecutables.Count -ne 1) {
        throw 'Staging must contain exactly one VaultAutoUnlock.exe.'
    }
    $applicationSignature = Get-AuthenticodeSignature -LiteralPath (
        $firstPartyExecutables[0].FullName
    )
    if ($applicationSignature.Status -ne 'NotSigned') {
        throw "VaultAutoUnlock.exe must be unsigned; signature status is $($applicationSignature.Status)."
    }
}

if (-not [String]::IsNullOrWhiteSpace($InstallerPath)) {
    $resolvedInstaller = [IO.Path]::GetFullPath($InstallerPath)
    if (-not (Test-Path -LiteralPath $resolvedInstaller -PathType Leaf)) {
        throw "InstallerPath was not found: $resolvedInstaller"
    }
    if ([IO.Path]::GetFileName($resolvedInstaller) -ne $expectedWindowsAssetName) {
        throw 'Installer filename does not match canonical release metadata.'
    }
    $signature = Get-AuthenticodeSignature -LiteralPath $resolvedInstaller
    if ($signature.Status -ne 'NotSigned') {
        throw "Installer must be unsigned; signature status is $($signature.Status)."
    }
}

Write-Output 'Windows installer and release identity contract passed.'
