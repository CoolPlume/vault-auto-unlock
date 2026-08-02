[CmdletBinding()]
param(
    [string]$XamlPath,
    [string]$ProjectPath,
    [string]$CodeBehindPath,
    [string]$FrontendBridgeHeaderPath,
    [string]$FrontendBridgeSourcePath
)

$ErrorActionPreference = 'Stop'
$windowsDirectory = Join-Path $PSScriptRoot '..\windows'

if ([String]::IsNullOrWhiteSpace($XamlPath)) {
    $XamlPath = Join-Path $windowsDirectory 'app\MainWindow.xaml'
}
if ([String]::IsNullOrWhiteSpace($ProjectPath)) {
    $ProjectPath = Join-Path $windowsDirectory 'VaultAutoUnlock.vcxproj'
}
if ([String]::IsNullOrWhiteSpace($CodeBehindPath)) {
    $CodeBehindPath = Join-Path $windowsDirectory 'app\MainWindow.xaml.cpp'
}
if ([String]::IsNullOrWhiteSpace($FrontendBridgeHeaderPath)) {
    $FrontendBridgeHeaderPath = Join-Path `
        $windowsDirectory '..\app\windows\frontend_bridge_windows.h'
}
if ([String]::IsNullOrWhiteSpace($FrontendBridgeSourcePath)) {
    $FrontendBridgeSourcePath = Join-Path `
        $windowsDirectory '..\app\windows\frontend_bridge_windows.cpp'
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

function Assert-SingleNode {
    param(
        [Parameter(Mandatory)] [Xml.XmlDocument]$Document,
        [Parameter(Mandatory)] [string]$XPath,
        [Parameter(Mandatory)] [Xml.XmlNamespaceManager]$Namespace,
        [Parameter(Mandatory)] [string]$Description
    )

    $nodes = @($Document.SelectNodes($XPath, $Namespace))
    if ($nodes.Count -ne 1) {
        throw "Expected exactly one $Description; found $($nodes.Count)."
    }
    return $nodes[0]
}

function Assert-NamedElement {
    param(
        [Parameter(Mandatory)] [Xml.XmlDocument]$Document,
        [Parameter(Mandatory)] [Xml.XmlNamespaceManager]$Namespace,
        [Parameter(Mandatory)] [string]$Name,
        [Parameter(Mandatory)] [string]$Element,
        [string]$AncestorName
    )

    $namePredicate = '[@x:Name="' + $Name + '"]'
    if ([String]::IsNullOrWhiteSpace($AncestorName)) {
        $xpath = '//ui:' + $Element + $namePredicate
    }
    else {
        $xpath = '//*[@x:Name="' + $AncestorName + '"]//ui:' + `
            $Element + $namePredicate
    }
    $node = Assert-SingleNode `
        -Document $Document `
        -XPath $xpath `
        -Namespace $Namespace `
        -Description "$Element named $Name"

    $automationId = $node.GetAttribute('AutomationProperties.AutomationId')
    if ($automationId -ne $Name) {
        throw (
            "$Element named $Name must use the same stable AutomationId; " +
            "found '$automationId'."
        )
    }
    return $node
}

function Get-DelimitedContent {
    param(
        [Parameter(Mandatory)] [string]$Source,
        [Parameter(Mandatory)] [int]$OpenIndex,
        [Parameter(Mandatory)] [char]$OpenCharacter,
        [Parameter(Mandatory)] [char]$CloseCharacter,
        [Parameter(Mandatory)] [string]$Description
    )

    if ($OpenIndex -lt 0 -or $OpenIndex -ge $Source.Length -or
        $Source[$OpenIndex] -ne $OpenCharacter) {
        throw "Could not locate the opening delimiter for $Description."
    }

    $depth = 0
    for ($index = $OpenIndex; $index -lt $Source.Length; ++$index) {
        if ($Source[$index] -eq $OpenCharacter) {
            ++$depth
        }
        elseif ($Source[$index] -eq $CloseCharacter) {
            --$depth
            if ($depth -eq 0) {
                return $Source.Substring($OpenIndex + 1, $index - $OpenIndex - 1)
            }
        }
    }

    throw "Could not locate the closing delimiter for $Description."
}

function Get-CppBlock {
    param(
        [Parameter(Mandatory)] [string]$Source,
        [Parameter(Mandatory)] [string]$SignaturePattern,
        [Parameter(Mandatory)] [string]$Description
    )

    $matches = @(
        [Regex]::Matches(
            $Source,
            $SignaturePattern,
            [Text.RegularExpressions.RegexOptions]::Multiline
        )
    )
    if ($matches.Count -ne 1) {
        throw "Expected exactly one $Description definition; found $($matches.Count)."
    }

    $openIndex = $Source.IndexOf('{', $matches[0].Index + $matches[0].Length)
    if ($openIndex -lt 0) {
        throw "Could not locate the body for $Description."
    }
    return Get-DelimitedContent `
        -Source $Source `
        -OpenIndex $openIndex `
        -OpenCharacter '{' `
        -CloseCharacter '}' `
        -Description $Description
}

function Assert-SourcePattern {
    param(
        [Parameter(Mandatory)] [string]$Source,
        [Parameter(Mandatory)] [string]$Pattern,
        [Parameter(Mandatory)] [string]$Description
    )

    if (-not [Regex]::IsMatch(
        $Source,
        $Pattern,
        [Text.RegularExpressions.RegexOptions]::Singleline
    )) {
        throw "Missing code-behind contract: $Description."
    }
}

function Get-CppEventHandlerSource {
    param(
        [Parameter(Mandatory)] [string]$Block,
        [Parameter(Mandatory)] [string]$Control,
        [Parameter(Mandatory)] [string]$Event
    )

    $registrationPattern =
        '(?<![A-Za-z0-9_])' + [Regex]::Escape($Control) +
        '\s*\(\s*\)\s*\.\s*' +
        [Regex]::Escape($Event) + '\s*\('
    $registrations = @(
        [Regex]::Matches(
            $Block,
            $registrationPattern,
            [Text.RegularExpressions.RegexOptions]::Singleline
        )
    )
    if ($registrations.Count -ne 1) {
        throw (
            "Expected exactly one $Control.$Event event registration; " +
            "found $($registrations.Count)."
        )
    }

    $openIndex =
        $registrations[0].Index + $registrations[0].Length - 1
    $argument = Get-DelimitedContent `
        -Source $Block `
        -OpenIndex $openIndex `
        -OpenCharacter '(' `
        -CloseCharacter ')' `
        -Description "$Control.$Event registration"
    $trimmedArgument = $argument.Trim()
    if ($trimmedArgument -notmatch '^[A-Za-z_][A-Za-z0-9_]*$') {
        return $trimmedArgument
    }

    $handlerName = $trimmedArgument
    $handlerSignature =
        '(?:const\s+)?auto\s+' + [Regex]::Escape($handlerName) +
        '\s*=\s*\[[^\]]*\]\s*\([^)]*\)'
    return Get-CppBlock `
        -Source $Block `
        -SignaturePattern $handlerSignature `
        -Description "$handlerName event handler"
}

function Assert-CppEventRoute {
    param(
        [Parameter(Mandatory)] [string]$Block,
        [Parameter(Mandatory)] [string]$Control,
        [Parameter(Mandatory)] [string]$Event,
        [Parameter(Mandatory)] [string[]]$TargetPatterns
    )

    $handler = Get-CppEventHandlerSource `
        -Block $Block `
        -Control $Control `
        -Event $Event
    foreach ($targetPattern in $TargetPatterns) {
        Assert-SourcePattern `
            -Source $handler `
            -Pattern $targetPattern `
            -Description "$Control.$Event route to $targetPattern"
    }
}

$resolvedXamlPath = Resolve-RequiredFile $XamlPath 'WinUI shell XAML'
$resolvedProjectPath = Resolve-RequiredFile `
    $ProjectPath `
    'Windows production project'
$resolvedCodeBehindPath = Resolve-RequiredFile `
    $CodeBehindPath `
    'WinUI shell code-behind'
$resolvedFrontendBridgeHeaderPath = Resolve-RequiredFile `
    $FrontendBridgeHeaderPath `
    'Windows Frontend Bridge header'
$resolvedFrontendBridgeSourcePath = Resolve-RequiredFile `
    $FrontendBridgeSourcePath `
    'Windows Frontend Bridge source'
$resolvedAppCodeBehindPath = Resolve-RequiredFile `
    (Join-Path $windowsDirectory 'app\App.xaml.cpp') `
    'WinUI application code-behind'
$resolvedAppEntryPath = Resolve-RequiredFile `
    (Join-Path $windowsDirectory 'app\main.cpp') `
    'WinUI application entry point'
$resolvedActivationRouterPath = Resolve-RequiredFile `
    (Join-Path $PSScriptRoot '..\app\windows\ui_activation_router_windows.cpp') `
    'Windows UI activation router'
$resolvedResidentSurfacePath = Resolve-RequiredFile `
    (Join-Path $PSScriptRoot '..\platform\windows\resident_surface_windows.cpp') `
    'Windows Resident Surface implementation'
$resolvedLaunchRoutingSmokePath = Resolve-RequiredFile `
    (Join-Path $PSScriptRoot 'windows_launch_routing_smoke.ps1') `
    'Windows launch-routing smoke'

[xml]$xaml = Get-Content -Raw -Encoding UTF8 -LiteralPath $resolvedXamlPath
$xamlNamespace = New-Object Xml.XmlNamespaceManager($xaml.NameTable)
$presentationNamespace = 'http://schemas.microsoft.com/winfx/2006/xaml/presentation'
$xamlLanguageNamespace = 'http://schemas.microsoft.com/winfx/2006/xaml'
$xamlNamespace.AddNamespace('ui', $presentationNamespace)
$xamlNamespace.AddNamespace('x', $xamlLanguageNamespace)

$null = Assert-SingleNode `
    -Document $xaml `
    -XPath '/ui:Window' `
    -Namespace $xamlNamespace `
    -Description 'built-in WinUI Window root'

$micaBackdrop = Assert-SingleNode `
    -Document $xaml `
    -XPath '/ui:Window/ui:Window.SystemBackdrop/ui:MicaBackdrop' `
    -Namespace $xamlNamespace `
    -Description 'Window.SystemBackdrop MicaBackdrop'
if ($micaBackdrop.HasAttribute('Kind')) {
    throw 'MicaBackdrop must use its Base default; an explicit Kind crashes the self-contained runtime.'
}

$null = Assert-SingleNode `
    -Document $xaml `
    -XPath '//ui:TitleBar' `
    -Namespace $xamlNamespace `
    -Description 'built-in WinUI TitleBar'

$navigationViews = @($xaml.SelectNodes('//ui:NavigationView', $xamlNamespace))
if ($navigationViews.Count -ne 1) {
    throw "Expected exactly one built-in NavigationView; found $($navigationViews.Count)."
}

$navigationItems = @(
    $navigationViews[0].SelectNodes('.//ui:NavigationViewItem', $xamlNamespace)
)
$expectedAutomationIds = @(
    'OverviewNavigationItem',
    'AutomaticUnlockNavigationItem',
    'ResidentModeNavigationItem',
    'DiagnosticsNavigationItem'
)
if ($navigationItems.Count -ne $expectedAutomationIds.Count) {
    throw "Expected exactly four NavigationViewItem destinations; found $($navigationItems.Count)."
}

$actualAutomationIds = @(
    $navigationItems |
        ForEach-Object { $_.GetAttribute('AutomationProperties.AutomationId') }
)
if (@($actualAutomationIds | Where-Object { [String]::IsNullOrWhiteSpace($_) }).Count -ne 0) {
    throw 'Every NavigationViewItem must have a literal AutomationProperties.AutomationId.'
}
if (@($actualAutomationIds | Select-Object -Unique).Count -ne $actualAutomationIds.Count) {
    throw 'NavigationViewItem AutomationProperties.AutomationId values must be unique.'
}
$automationIdDifference = @(
    Compare-Object `
        -ReferenceObject $expectedAutomationIds `
        -DifferenceObject $actualAutomationIds
)
if ($automationIdDifference.Count -ne 0) {
    throw (
        'NavigationViewItem AutomationProperties.AutomationId values must be: ' +
        ($expectedAutomationIds -join ', ') +
        ". Actual: " +
        ($actualAutomationIds -join ', ')
    )
}

$pageHost = Assert-SingleNode `
    -Document $xaml `
    -XPath '//*[@x:Name="PageHost"]' `
    -Namespace $xamlNamespace `
    -Description 'PageHost element'

$draftRegion = Assert-SingleNode `
    -Document $xaml `
    -XPath '//*[@x:Name="DraftRegion"]' `
    -Namespace $xamlNamespace `
    -Description 'DraftRegion element'

$pageSurface = Assert-SingleNode `
    -Document $xaml `
    -XPath '//*[@x:Name="PageHost"]/ui:Grid[@x:Name="PageSurface"]' `
    -Namespace $xamlNamespace `
    -Description 'PageSurface page container'

$expectedPages = @(
    'OverviewPage',
    'AutomaticUnlockPage',
    'ResidentModePage',
    'DiagnosticsPage'
)
$pageScrollViewers = @(
    $pageSurface.SelectNodes('./ui:ScrollViewer', $xamlNamespace)
)
if ($pageScrollViewers.Count -ne $expectedPages.Count) {
    throw (
        'PageSurface must contain exactly four independent ScrollViewer pages; ' +
        "found $($pageScrollViewers.Count)."
    )
}
$actualPages = @(
    $pageScrollViewers |
        ForEach-Object { $_.GetAttribute('Name', $xamlLanguageNamespace) }
)
$pageDifference = @(
    Compare-Object -ReferenceObject $expectedPages -DifferenceObject $actualPages
)
if ($pageDifference.Count -ne 0) {
    throw (
        'The four page names must be: ' + ($expectedPages -join ', ') +
        '. Actual: ' + ($actualPages -join ', ')
    )
}
foreach ($page in $pageScrollViewers) {
    $name = $page.GetAttribute('Name', $xamlLanguageNamespace)
    if ($page.GetAttribute('AutomationProperties.AutomationId') -ne $name) {
        throw "Page $name must expose its stable name as its AutomationId."
    }
    if ($page.GetAttribute('HorizontalScrollMode') -ne 'Disabled') {
        throw "Page $name must disable horizontal scrolling."
    }
    if ($page.GetAttribute('VerticalScrollMode') -ne 'Auto') {
        throw "Page $name must retain independent vertical scrolling."
    }
}
if ($pageScrollViewers[0].HasAttribute('Visibility') -and
    $pageScrollViewers[0].GetAttribute('Visibility') -ne 'Visible') {
    throw 'OverviewPage must be the initially visible page.'
}
foreach ($page in $pageScrollViewers | Select-Object -Skip 1) {
    if ($page.GetAttribute('Visibility') -ne 'Collapsed') {
        throw (
            $page.GetAttribute('Name', $xamlLanguageNamespace) +
            ' must initially be collapsed.'
        )
    }
}

$pageHeadingContracts = @(
    @{ Page = 'OverviewPage'; AutomationId = 'OverviewPageHeading'; TextCodePoints = @(0x6982, 0x89C8) },
    @{ Page = 'AutomaticUnlockPage'; AutomationId = 'AutomaticUnlockPageHeading'; TextCodePoints = @(0x81EA, 0x52A8, 0x89E3, 0x9501) },
    @{ Page = 'ResidentModePage'; AutomationId = 'ResidentModePageHeading'; TextCodePoints = @(0x9A7B, 0x7559, 0x6A21, 0x5F0F) },
    @{ Page = 'DiagnosticsPage'; AutomationId = 'DiagnosticsPageHeading'; TextCodePoints = @(0x8BCA, 0x65AD, 0x4E0E, 0x7EF4, 0x62A4) }
)
foreach ($headingContract in $pageHeadingContracts) {
    $headingXPath = (
        '//*[@x:Name="{0}"]' +
        '//ui:TextBlock[@AutomationProperties.AutomationId="{1}"]'
    ) -f $headingContract.Page, $headingContract.AutomationId
    $heading = Assert-SingleNode `
        -Document $xaml `
        -XPath $headingXPath `
        -Namespace $xamlNamespace `
        -Description "$($headingContract.Page) destination heading"
    $expectedHeadingText = (
        $headingContract.TextCodePoints | ForEach-Object { [char]$_ }
    ) -join ''
    if ($heading.GetAttribute('Text') -cne $expectedHeadingText) {
        throw (
            "$($headingContract.AutomationId) must expose the page title " +
            "'$expectedHeadingText'."
        )
    }
}

$requiredPageControls = @(
    @{ Page = 'OverviewPage'; Name = 'OverviewSummaryTitle'; Element = 'TextBlock' },
    @{ Page = 'OverviewPage'; Name = 'OverviewPrimaryAction'; Element = 'Button' },
    @{ Page = 'OverviewPage'; Name = 'OverviewFirstConfigurationRegion'; Element = 'StackPanel' },
    @{ Page = 'OverviewPage'; Name = 'FirstConfigurationPasswordStatus'; Element = 'TextBlock' },
    @{ Page = 'OverviewPage'; Name = 'FirstConfigurationPasswordAction'; Element = 'Button' },
    @{ Page = 'OverviewPage'; Name = 'FirstConfigurationLoginBehaviorStatus'; Element = 'TextBlock' },
    @{ Page = 'OverviewPage'; Name = 'FirstConfigurationLoginBehaviorAction'; Element = 'Button' },
    @{ Page = 'OverviewPage'; Name = 'FirstConfigurationApplyStatus'; Element = 'TextBlock' },
    @{ Page = 'OverviewPage'; Name = 'FirstConfigurationApplyAction'; Element = 'Button' },
    @{ Page = 'OverviewPage'; Name = 'FirstConfigurationManualTestStatus'; Element = 'TextBlock' },
    @{ Page = 'OverviewPage'; Name = 'FirstConfigurationManualTestAction'; Element = 'Button' },
    @{ Page = 'OverviewPage'; Name = 'OverviewOnePasswordStatus'; Element = 'TextBlock' },
    @{ Page = 'OverviewPage'; Name = 'OverviewLoginBehaviorStatus'; Element = 'TextBlock' },
    @{ Page = 'OverviewPage'; Name = 'OverviewCredentialStatus'; Element = 'TextBlock' },
    @{ Page = 'OverviewPage'; Name = 'OverviewLastResultText'; Element = 'TextBlock' },
    @{ Page = 'OverviewPage'; Name = 'OverviewLastResultTime'; Element = 'TextBlock' },
    @{ Page = 'OverviewPage'; Name = 'OverviewRefreshButton'; Element = 'Button' },
    @{ Page = 'AutomaticUnlockPage'; Name = 'CredentialStorageNotice'; Element = 'InfoBar' },
    @{ Page = 'AutomaticUnlockPage'; Name = 'ThirdPartyIdentityNotice'; Element = 'InfoBar' },
    @{ Page = 'AutomaticUnlockPage'; Name = 'PasswordInput'; Element = 'PasswordBox' },
    @{ Page = 'AutomaticUnlockPage'; Name = 'PasswordConfirmationInput'; Element = 'PasswordBox' },
    @{ Page = 'AutomaticUnlockPage'; Name = 'PasswordValidationError'; Element = 'TextBlock' },
    @{ Page = 'AutomaticUnlockPage'; Name = 'PasswordConfirmationValidationError'; Element = 'TextBlock' },
    @{ Page = 'AutomaticUnlockPage'; Name = 'ClearPasswordButton'; Element = 'Button' },
    @{ Page = 'AutomaticUnlockPage'; Name = 'LoginUnlockToggle'; Element = 'ToggleSwitch' },
    @{ Page = 'AutomaticUnlockPage'; Name = 'LoginUnlockValidationError'; Element = 'TextBlock' },
    @{ Page = 'AutomaticUnlockPage'; Name = 'LoginDelayInput'; Element = 'NumberBox' },
    @{ Page = 'AutomaticUnlockPage'; Name = 'LoginDelayValidationError'; Element = 'TextBlock' },
    @{ Page = 'AutomaticUnlockPage'; Name = 'UnlockTimeoutInput'; Element = 'NumberBox' },
    @{ Page = 'AutomaticUnlockPage'; Name = 'UnlockTimeoutValidationError'; Element = 'TextBlock' },
    @{ Page = 'AutomaticUnlockPage'; Name = 'ManualUnlockTestButton'; Element = 'Button' },
    @{ Page = 'AutomaticUnlockPage'; Name = 'CancelUnlockTestButton'; Element = 'Button' },
    @{ Page = 'AutomaticUnlockPage'; Name = 'UnlockTestProgress'; Element = 'ProgressRing' },
    @{ Page = 'AutomaticUnlockPage'; Name = 'UnlockTestStatus'; Element = 'TextBlock' },
    @{ Page = 'ResidentModePage'; Name = 'ResidentStartupToggle'; Element = 'ToggleSwitch' },
    @{ Page = 'ResidentModePage'; Name = 'ClosePreferenceInput'; Element = 'ComboBox' },
    @{ Page = 'ResidentModePage'; Name = 'StartupDesiredState'; Element = 'TextBlock' },
    @{ Page = 'ResidentModePage'; Name = 'StartupActualState'; Element = 'TextBlock' },
    @{ Page = 'ResidentModePage'; Name = 'StartupDriftNotice'; Element = 'InfoBar' },
    @{ Page = 'ResidentModePage'; Name = 'RepairStartupButton'; Element = 'Button' },
    @{ Page = 'ResidentModePage'; Name = 'OpenStartupSettingsButton'; Element = 'Button' },
    @{ Page = 'ResidentModePage'; Name = 'StartupRepairProgress'; Element = 'ProgressRing' },
    @{ Page = 'ResidentModePage'; Name = 'StartupRepairStatus'; Element = 'TextBlock' },
    @{ Page = 'DiagnosticsPage'; Name = 'DiagnosticsSummary'; Element = 'TextBox' },
    @{ Page = 'DiagnosticsPage'; Name = 'CopyDiagnosticsButton'; Element = 'Button' },
    @{ Page = 'DiagnosticsPage'; Name = 'CopyDiagnosticsStatus'; Element = 'TextBlock' },
    @{ Page = 'DiagnosticsPage'; Name = 'SettingsFilePath'; Element = 'TextBlock' },
    @{ Page = 'DiagnosticsPage'; Name = 'LastResultFilePath'; Element = 'TextBlock' },
    @{ Page = 'DiagnosticsPage'; Name = 'OpenSettingsFolderButton'; Element = 'Button' },
    @{ Page = 'DiagnosticsPage'; Name = 'ReloadSettingsButton'; Element = 'Button' },
    @{ Page = 'DiagnosticsPage'; Name = 'ReloadSettingsNotice'; Element = 'InfoBar' },
    @{ Page = 'DiagnosticsPage'; Name = 'DiagnosticsStartupStatus'; Element = 'TextBlock' },
    @{ Page = 'DiagnosticsPage'; Name = 'DiagnosticsStartupDetail'; Element = 'TextBlock' },
    @{ Page = 'DiagnosticsPage'; Name = 'DiagnosticsRepairStartupButton'; Element = 'Button' },
    @{ Page = 'DiagnosticsPage'; Name = 'DiagnosticsOpenStartupSettingsButton'; Element = 'Button' },
    @{ Page = 'DiagnosticsPage'; Name = 'RawDiagnosticsExpander'; Element = 'Expander' },
    @{ Page = 'DiagnosticsPage'; Name = 'RawDiagnosticsText'; Element = 'TextBox' },
    @{ Page = 'DiagnosticsPage'; Name = 'ResetSettingsRegion'; Element = 'Border' },
    @{ Page = 'DiagnosticsPage'; Name = 'ResetSettingsButton'; Element = 'Button' }
)
foreach ($control in $requiredPageControls) {
    $null = Assert-NamedElement `
        -Document $xaml `
        -Namespace $xamlNamespace `
        -Name $control.Name `
        -Element $control.Element `
        -AncestorName $control.Page
}

foreach ($shellNotice in @(
    @{ Name = 'CompatibilityAdvisory'; Element = 'InfoBar' },
    @{ Name = 'ShellNotice'; Element = 'InfoBar' }
)) {
    $null = Assert-NamedElement `
        -Document $xaml `
        -Namespace $xamlNamespace `
        -Name $shellNotice.Name `
        -Element $shellNotice.Element
}

$passwordInputs = @(
    $xaml.SelectNodes('//ui:PasswordBox', $xamlNamespace)
)
if ($passwordInputs.Count -ne 2) {
    throw "Expected exactly two native PasswordBox fields; found $($passwordInputs.Count)."
}
foreach ($passwordInput in $passwordInputs) {
    if ($passwordInput.HasAttribute('Password')) {
        throw 'PasswordBox values must never be declared in XAML.'
    }
    if ($passwordInput.GetAttribute('PasswordRevealMode') -ne 'Peek') {
        throw 'PasswordBox fields must use the native press-and-hold Peek behavior.'
    }
}

$loginDelayInput = Assert-NamedElement `
    -Document $xaml `
    -Namespace $xamlNamespace `
    -Name 'LoginDelayInput' `
    -Element 'NumberBox' `
    -AncestorName 'AutomaticUnlockPage'
if ($loginDelayInput.GetAttribute('Minimum') -ne '0' -or
    $loginDelayInput.GetAttribute('Maximum') -ne '600') {
    throw 'LoginDelayInput must expose the existing 0-600 second range.'
}
$unlockTimeoutInput = Assert-NamedElement `
    -Document $xaml `
    -Namespace $xamlNamespace `
    -Name 'UnlockTimeoutInput' `
    -Element 'NumberBox' `
    -AncestorName 'AutomaticUnlockPage'
if ($unlockTimeoutInput.GetAttribute('Minimum') -ne '10' -or
    $unlockTimeoutInput.GetAttribute('Maximum') -ne '180') {
    throw 'UnlockTimeoutInput must expose the existing 10-180 second range.'
}

$closePreference = Assert-NamedElement `
    -Document $xaml `
    -Namespace $xamlNamespace `
    -Name 'ClosePreferenceInput' `
    -Element 'ComboBox' `
    -AncestorName 'ResidentModePage'
$closePreferenceOptions = @(
    $closePreference.SelectNodes('./ui:ComboBoxItem', $xamlNamespace) |
        ForEach-Object { $_.GetAttribute('Content') }
)
$expectedClosePreferenceOptions = @(
    '5q+P5qyh6K+i6Zeu',
    '6YCA5Ye656iL5bqP',
    '6am755WZ5qih5byP'
) | ForEach-Object {
    [Text.Encoding]::UTF8.GetString([Convert]::FromBase64String($_))
}
if (@(
    Compare-Object `
        -ReferenceObject $expectedClosePreferenceOptions `
        -DifferenceObject $closePreferenceOptions
).Count -ne 0) {
    throw 'ClosePreferenceInput must retain Ask, Exit, and Resident choices.'
}

if ($draftRegion.GetAttribute('Grid.Row') -ne '2' -or
    $draftRegion.GetAttribute('MinHeight') -notmatch '^\d+(?:\.\d+)?$' -or
    $draftRegion.HasAttribute('Height')) {
    throw 'DraftRegion must remain outside page scrollers with a stable minimum height and auto growth.'
}
foreach ($draftControl in @(
    @{ Name = 'DraftProgressRing'; Element = 'ProgressRing' },
    @{ Name = 'DraftStatusTitle'; Element = 'TextBlock' },
    @{ Name = 'DraftStatusDetail'; Element = 'TextBlock' },
    @{ Name = 'DiscardDraftButton'; Element = 'Button' },
    @{ Name = 'SaveAndApplyButton'; Element = 'Button' }
)) {
    $null = Assert-NamedElement `
        -Document $xaml `
        -Namespace $xamlNamespace `
        -Name $draftControl.Name `
        -Element $draftControl.Element `
        -AncestorName 'DraftRegion'
}
if ((Assert-NamedElement `
        -Document $xaml `
        -Namespace $xamlNamespace `
        -Name 'DraftStatusDetail' `
        -Element 'TextBlock').GetAttribute('TextWrapping') -ne 'Wrap') {
    throw 'DraftStatusDetail must wrap for large text and long localized copy.'
}

$dialogHost = Assert-NamedElement `
    -Document $xaml `
    -Namespace $xamlNamespace `
    -Name 'DialogHost' `
    -Element 'Grid'
$null = $dialogHost

$sidebarResizeThumb = Assert-NamedElement `
    -Document $xaml `
    -Namespace $xamlNamespace `
    -Name 'SidebarResizeThumb' `
    -Element 'Thumb'
if ($sidebarResizeThumb.GetAttribute('Visibility') -ne 'Collapsed') {
    throw 'SidebarResizeThumb must remain hidden until code-behind selects Expanded form.'
}
$null = Assert-NamedElement `
    -Document $xaml `
    -Namespace $xamlNamespace `
    -Name 'SidebarWidthSlider' `
    -Element 'Slider'

$paneIdentity = Assert-SingleNode `
    -Document $xaml `
    -XPath '//ui:NavigationView.PaneHeader//*[@AutomationProperties.AutomationId="ProductIdentity"]' `
    -Namespace $xamlNamespace `
    -Description 'NavigationView product identity header'
$null = $paneIdentity

$xamlSource = Get-Content -Raw -Encoding UTF8 -LiteralPath $resolvedXamlPath
$codeBehindSource = Get-Content `
    -Raw `
    -Encoding UTF8 `
    -LiteralPath $resolvedCodeBehindPath
$frontendBridgeHeaderSource = Get-Content `
    -Raw `
    -Encoding UTF8 `
    -LiteralPath $resolvedFrontendBridgeHeaderPath
$frontendBridgeSource = Get-Content `
    -Raw `
    -Encoding UTF8 `
    -LiteralPath $resolvedFrontendBridgeSourcePath
$appCodeBehindSource = Get-Content `
    -Raw `
    -Encoding UTF8 `
    -LiteralPath $resolvedAppCodeBehindPath
$appEntrySource = Get-Content `
    -Raw `
    -Encoding UTF8 `
    -LiteralPath $resolvedAppEntryPath
$residentSurfaceSource = Get-Content `
    -Raw `
    -Encoding UTF8 `
    -LiteralPath $resolvedResidentSurfacePath
$launchRoutingSmokeSource = Get-Content `
    -Raw `
    -Encoding UTF8 `
    -LiteralPath $resolvedLaunchRoutingSmokePath
foreach ($placeholderMarker in @(
    '5YaF5a655q2j5Zyo6L+B56e7',
    '6K6+572u5pON5L2c5bCa5pyq5o6l5YWl',
    '6K6+572u5pON5L2c6aKE55WZ5Yy6'
) | ForEach-Object {
    [Text.Encoding]::UTF8.GetString([Convert]::FromBase64String($_))
}) {
    if ($xamlSource.Contains($placeholderMarker) -or
        $codeBehindSource.Contains($placeholderMarker)) {
        throw "The WinUI management runtime still contains placeholder copy: $placeholderMarker"
    }
}
if ($codeBehindSource -match '(?i)\b(?:placeholder|coming soon|not implemented)\b') {
    throw 'The WinUI management code-behind must not contain runtime placeholders.'
}
if ($xamlSource -match '(?i)last-status\.txt|SettingsStore|LastResultStore') {
    throw 'XAML must not directly name or bind internal persistence details.'
}

$currentActivationIndex = $appEntrySource.IndexOf(
    'AppInstance::GetCurrent()'
)
$activationArgumentsIndex = $appEntrySource.IndexOf(
    'GetActivatedEventArgs()'
)
$registrationIndex = $appEntrySource.IndexOf(
    'AppInstance::FindOrRegisterForKey'
)
if ($currentActivationIndex -lt 0 -or
    $activationArgumentsIndex -le $currentActivationIndex -or
    $registrationIndex -le $activationArgumentsIndex) {
    throw (
        'Windows AppInstance activation arguments must be captured from the ' +
        'current instance before key registration.'
    )
}
Assert-SourcePattern `
    -Source $appEntrySource `
    -Pattern 'RedirectActivationFromMta\s*\(\s*registered\s*,\s*activationArguments\s*\)' `
    -Description 'MTA AppInstance redirection with captured activation arguments'
$redirectActivationBody = Get-CppBlock `
    -Source $appEntrySource `
    -SignaturePattern 'void\s+RedirectActivationFromMta\s*\([^)]*\)' `
    -Description 'RedirectActivationFromMta'
Assert-SourcePattern `
    -Source $redirectActivationBody `
    -Pattern 'winrt::agile_ref<[^>]*AppInstance>\s*agileTargetInstance' `
    -Description 'agile target AppInstance redirection reference'
Assert-SourcePattern `
    -Source $redirectActivationBody `
    -Pattern 'winrt::agile_ref<[^>]*AppActivationArguments>\s*agileActivationArguments' `
    -Description 'agile activation-arguments redirection reference'
if ($redirectActivationBody -match 'FindOrRegisterForKey') {
    throw 'The MTA redirection helper must not register a second AppInstance key.'
}

$applyDestinationBody = Get-CppBlock `
    -Source $codeBehindSource `
    -SignaturePattern 'void\s+MainWindow::ApplyDestination\s*\([^)]*\)' `
    -Description 'MainWindow::ApplyDestination'
foreach ($destinationPage in @(
    @{ Page = 'OverviewPage'; Destination = 'Overview' },
    @{ Page = 'AutomaticUnlockPage'; Destination = 'AutomaticUnlock' },
    @{ Page = 'ResidentModePage'; Destination = 'ResidentMode' },
    @{ Page = 'DiagnosticsPage'; Destination = 'Diagnostics' }
)) {
    $visibilityPattern =
        [Regex]::Escape($destinationPage.Page) +
        '\s*\(\s*\)\s*\.\s*Visibility\s*\(\s*VisibleIf\s*\(\s*' +
        'destination\s*==\s*(?:opa::management::)?ManagementDestination::' +
        [Regex]::Escape($destinationPage.Destination) + '\s*\)\s*\)'
    Assert-SourcePattern `
        -Source $applyDestinationBody `
        -Pattern $visibilityPattern `
        -Description (
            "$($destinationPage.Page) Visibility projection for " +
            "$($destinationPage.Destination)"
        )
}

$wireManagementBody = Get-CppBlock `
    -Source $codeBehindSource `
    -SignaturePattern 'void\s+MainWindow::WireManagementEvents\s*\(\s*\)' `
    -Description 'MainWindow::WireManagementEvents'

$draftInputEvents = @(
    @{ Control = 'PasswordInput'; Event = 'PasswordChanged' },
    @{ Control = 'PasswordConfirmationInput'; Event = 'PasswordChanged' },
    @{ Control = 'LoginUnlockToggle'; Event = 'Toggled' },
    @{ Control = 'LoginDelayInput'; Event = 'ValueChanged' },
    @{ Control = 'UnlockTimeoutInput'; Event = 'ValueChanged' },
    @{ Control = 'ResidentStartupToggle'; Event = 'Toggled' },
    @{ Control = 'ClosePreferenceInput'; Event = 'SelectionChanged' }
)
foreach ($inputEvent in $draftInputEvents) {
    Assert-CppEventRoute `
        -Block $wireManagementBody `
        -Control $inputEvent.Control `
        -Event $inputEvent.Event `
        -TargetPatterns @('UpdateDraftFromControls\s*\(\s*\)')
}

$buttonEvents = @(
    @{
        Control = 'OverviewPrimaryAction'
        Targets = @('InvokeOverviewAction\s*\(\s*\)')
    },
    @{
        Control = 'OverviewRefreshButton'
        Targets = @('frontendBridge_\s*->\s*refresh\s*\(\s*\)')
    },
    @{
        Control = 'FirstConfigurationPasswordAction'
        Targets = @(
            'SelectDestination\s*\(\s*ManagementDestination::AutomaticUnlock\s*\)',
            'PasswordInput\s*\(\s*\)\s*\.\s*Focus\s*\('
        )
    },
    @{
        Control = 'FirstConfigurationLoginBehaviorAction'
        Targets = @(
            'SelectDestination\s*\(\s*ManagementDestination::AutomaticUnlock\s*\)',
            'LoginUnlockToggle\s*\(\s*\)\s*\.\s*Focus\s*\('
        )
    },
    @{
        Control = 'FirstConfigurationApplyAction'
        Targets = @('SaveAndApplyDraft\s*\(\s*\)')
    },
    @{
        Control = 'FirstConfigurationManualTestAction'
        Targets = @('StartManualUnlockTest\s*\(\s*\)')
    },
    @{
        Control = 'ClearPasswordButton'
        Targets = @('ConfirmClearPassword\s*\(\s*\)')
    },
    @{
        Control = 'ManualUnlockTestButton'
        Targets = @('StartManualUnlockTest\s*\(\s*\)')
    },
    @{
        Control = 'CancelUnlockTestButton'
        Targets = @('frontendBridge_\s*->\s*cancelUnlock\s*\(\s*\)')
    },
    @{
        Control = 'SaveAndApplyButton'
        Targets = @('SaveAndApplyDraft\s*\(\s*\)')
    },
    @{
        Control = 'DiscardDraftButton'
        Targets = @('DiscardDraft\s*\(\s*\)')
    },
    @{
        Control = 'RepairStartupButton'
        Targets = @('RepairStartup\s*\(\s*\)')
    },
    @{
        Control = 'DiagnosticsRepairStartupButton'
        Targets = @('RepairStartup\s*\(\s*\)')
    },
    @{
        Control = 'OpenStartupSettingsButton'
        Targets = @('OpenStartupSettings\s*\(\s*\)')
    },
    @{
        Control = 'DiagnosticsOpenStartupSettingsButton'
        Targets = @('OpenStartupSettings\s*\(\s*\)')
    },
    @{
        Control = 'CopyDiagnosticsButton'
        Targets = @('CopyDiagnostics\s*\(\s*\)')
    },
    @{
        Control = 'OpenSettingsFolderButton'
        Targets = @('OpenSettingsFolder\s*\(\s*\)')
    },
    @{
        Control = 'ReloadSettingsButton'
        Targets = @('ConfirmReloadSettings\s*\(\s*\)')
    },
    @{
        Control = 'ResetSettingsButton'
        Targets = @('ConfirmResetSettings\s*\(\s*\)')
    }
)
foreach ($buttonEvent in $buttonEvents) {
    Assert-CppEventRoute `
        -Block $wireManagementBody `
        -Control $buttonEvent.Control `
        -Event 'Click' `
        -TargetPatterns $buttonEvent.Targets
}

foreach ($passwordControl in @('PasswordInput', 'PasswordConfirmationInput')) {
    Assert-CppEventRoute `
        -Block $wireManagementBody `
        -Control $passwordControl `
        -Event 'LostFocus' `
        -TargetPatterns @('RemaskPasswordFields\s*\(\s*\)')
}
Assert-SourcePattern `
    -Source $wireManagementBody `
    -Pattern (
        'Activated\s*\([\s\S]*?WindowActivationState::Deactivated' +
        '[\s\S]*?RemaskPasswordFields\s*\(\s*\)'
    ) `
    -Description 'window deactivation remasks password fields'

$initializeManagementBody = Get-CppBlock `
    -Source $codeBehindSource `
    -SignaturePattern 'void\s+MainWindow::InitializeManagement\s*\([^)]*\)' `
    -Description 'MainWindow::InitializeManagement'
Assert-SourcePattern `
    -Source $initializeManagementBody `
    -Pattern 'Closed\s*\([\s\S]*?RemaskPasswordFields\s*\(\s*\)' `
    -Description 'window close remasks password fields before shutdown'

$sensitiveMethods = @(
    @{
        Name = 'SaveAndApplyDraft'
        Completion = 'frontendBridge_\s*->\s*saveAndApply\s*\([\s\S]*?RemaskPasswordFields\s*\(\s*\)'
        MinimumRemasks = 1
    },
    @{
        Name = 'DiscardDraft'
        Completion = 'frontendBridge_\s*->\s*discardDraft\s*\([\s\S]*?RemaskPasswordFields\s*\(\s*\)'
        MinimumRemasks = 1
    },
    @{
        Name = 'ReloadSettings'
        Completion = 'frontendBridge_\s*->\s*reload\s*\([\s\S]*?RemaskPasswordFields\s*\(\s*\)'
        MinimumRemasks = 1
    },
    @{
        Name = 'ResetSettings'
        Completion = 'frontendBridge_\s*->\s*reset\s*\([\s\S]*?RemaskPasswordFields\s*\(\s*\)'
        MinimumRemasks = 1
    },
    @{
        Name = 'HandleManagementEffect'
        Completion = 'UnlockCompletedEffect[\s\S]*?RemaskPasswordFields\s*\(\s*\)'
        MinimumRemasks = 1
    },
    @{
        Name = 'ConfirmClearPassword'
        Completion = 'co_await\s+dialog\.ShowAsync\s*\(\s*\)[\s\S]*?RemaskPasswordFields\s*\(\s*\)'
        MinimumRemasks = 2
    },
    @{
        Name = 'ConfirmReloadSettings'
        Completion = 'co_await\s+dialog\.ShowAsync\s*\(\s*\)[\s\S]*?RemaskPasswordFields\s*\(\s*\)'
        MinimumRemasks = 2
    },
    @{
        Name = 'ConfirmResetSettings'
        Completion = 'co_await\s+dialog\.ShowAsync\s*\(\s*\)[\s\S]*?RemaskPasswordFields\s*\(\s*\)'
        MinimumRemasks = 2
    }
)
$sensitiveMethodBodies = @{}
foreach ($sensitiveMethod in $sensitiveMethods) {
    $methodBody = Get-CppBlock `
        -Source $codeBehindSource `
        -SignaturePattern (
            '(?:bool|void|winrt::fire_and_forget)\s+MainWindow::' +
            [Regex]::Escape($sensitiveMethod.Name) + '\s*\('
        ) `
        -Description "MainWindow::$($sensitiveMethod.Name)"
    $sensitiveMethodBodies[$sensitiveMethod.Name] = $methodBody
    Assert-SourcePattern `
        -Source $methodBody `
        -Pattern $sensitiveMethod.Completion `
        -Description "$($sensitiveMethod.Name) completion remasks password fields"
    $remaskCount = @(
        [Regex]::Matches(
            $methodBody,
            'RemaskPasswordFields\s*\(\s*\)',
            [Text.RegularExpressions.RegexOptions]::Singleline
        )
    ).Count
    if ($remaskCount -lt $sensitiveMethod.MinimumRemasks) {
        throw (
            "MainWindow::$($sensitiveMethod.Name) must remask password fields " +
            "at least $($sensitiveMethod.MinimumRemasks) time(s); found $remaskCount."
        )
    }
}

$destructiveDialogMethods = @(
    'ConfirmClearPassword',
    'ConfirmReloadSettings',
    'ConfirmResetSettings'
)
foreach ($dialogMethod in $destructiveDialogMethods) {
    $dialogBody = $sensitiveMethodBodies[$dialogMethod]
    Assert-SourcePattern `
        -Source $dialogBody `
        -Pattern (
            'ContentDialog\s+(?<dialog>[A-Za-z_][A-Za-z0-9_]*)\s*;' +
            '[\s\S]*?\k<dialog>\.XamlRoot\s*\(\s*DialogHost\s*\(\s*\)' +
            '\s*\.\s*XamlRoot\s*\(\s*\)\s*\)'
        ) `
        -Description "$dialogMethod ContentDialog uses DialogHost.XamlRoot"
    Assert-SourcePattern `
        -Source $dialogBody `
        -Pattern (
            '\.DefaultButton\s*\(\s*(?:winrt::Microsoft::UI::Xaml::Controls::)?' +
            'ContentDialogButton::Close\s*\)'
        ) `
        -Description "$dialogMethod destructive dialog defaults to Close"
}

$dialogDeclarations = @(
    [Regex]::Matches(
        $codeBehindSource,
        '\bContentDialog\s+[A-Za-z_][A-Za-z0-9_]*\s*;',
        [Text.RegularExpressions.RegexOptions]::Singleline
    )
).Count
$dialogRootAssignments = @(
    [Regex]::Matches(
        $codeBehindSource,
        '\.XamlRoot\s*\(\s*DialogHost\s*\(\s*\)\s*\.\s*XamlRoot\s*\(\s*\)\s*\)',
        [Text.RegularExpressions.RegexOptions]::Singleline
    )
).Count
if ($dialogDeclarations -eq 0 -or $dialogRootAssignments -ne $dialogDeclarations) {
    throw (
        'Every runtime ContentDialog must use DialogHost.XamlRoot; found ' +
        "$dialogDeclarations dialog(s) and $dialogRootAssignments root assignment(s)."
    )
}

$frontendBridgeClassBody = Get-CppBlock `
    -Source $frontendBridgeHeaderSource `
    -SignaturePattern (
        'class\s+WindowsFrontendBridge\s+final\s*:\s*' +
        'public\s+std::enable_shared_from_this<WindowsFrontendBridge>'
    ) `
    -Description 'opa::windows::WindowsFrontendBridge'
if ($frontendBridgeHeaderSource -match '(?i)winrt[\\/]|Microsoft\.UI|DispatcherQueue|IInspectable|WindowsAppSDK') {
    throw 'Windows Frontend Bridge header must not expose WinUI or Windows App SDK types.'
}
if ($frontendBridgeSource -match '(?i)winrt[\\/]|Microsoft\.UI|DispatcherQueue|IInspectable|WindowsAppSDK') {
    throw 'Windows Frontend Bridge source must not depend on WinUI or Windows App SDK types.'
}
if ($frontendBridgeClassBody -match '\b(?:password|credential)\s*;') {
    throw 'Windows Frontend Bridge must not retain credential material as member state.'
}
if ($codeBehindSource -match 'runtime_\s*->\s*session\s*\(' -or
    $codeBehindSource -match 'opa::management::ManagementSession') {
    throw 'MainWindow must reach ManagementSession only through WindowsFrontendBridge.'
}
Assert-SourcePattern `
    -Source $codeBehindSource `
    -Pattern (
        '#include\s+"app/windows/frontend_bridge_windows\.h"' +
        '[\s\S]*?using\s+FrontendBridge\s*=\s*' +
        'opa::windows::WindowsFrontendBridge\s*;'
    ) `
    -Description 'MainWindow depends on the explicit Windows Frontend Bridge'
Assert-SourcePattern `
    -Source $initializeManagementBody `
    -Pattern 'std::make_shared\s*<\s*FrontendBridge\s*>\s*\(' `
    -Description 'MainWindow constructs the explicit Windows Frontend Bridge'

$frontendDraftBody = Get-CppBlock `
    -Source $frontendBridgeSource `
    -SignaturePattern (
        'void\s+WindowsFrontendBridge::updateDraft\s*' +
        '\(\s*WindowsFrontendSettingsDraft'
    ) `
    -Description 'WindowsFrontendBridge::updateDraft'
foreach ($draftField in @(
    'password',
    'loginUnlock',
    'residentStartup',
    'loginDelaySeconds',
    'unlockTimeoutSeconds',
    'closePreference'
)) {
    Assert-SourcePattern `
        -Source $frontendDraftBody `
        -Pattern (
            'draft\.' + [Regex]::Escape($draftField) + '\s*=\s*' +
            '(?:std::move\s*\(\s*)?input\.' + [Regex]::Escape($draftField)
        ) `
        -Description "WindowsFrontendSettingsDraft maps $draftField"
}

$bridgeSessionRoutes = @(
    @{ Method = 'selectDestination'; Calls = @('selectDestination') },
    @{ Method = 'updateDraft'; Calls = @('updateDraft', 'markDraftInvalid') },
    @{ Method = 'saveAndApply'; Calls = @('saveAndApply') },
    @{ Method = 'discardDraft'; Calls = @('discardDraft') },
    @{ Method = 'acknowledgeSaved'; Calls = @('acknowledgeSaved') },
    @{ Method = 'reload'; Calls = @('load') },
    @{ Method = 'reset'; Calls = @('resetSettings') },
    @{ Method = 'refresh'; Calls = @('refreshStartup', 'startProbe') },
    @{ Method = 'startManualUnlock'; Calls = @('startUnlock') },
    @{ Method = 'cancelUnlock'; Calls = @('cancelUnlock') },
    @{ Method = 'repairStartup'; Calls = @('repairStartup') },
    @{ Method = 'openStartupSystemSettings'; Calls = @('openStartupSystemSettings') },
    @{ Method = 'updateSidebarPreference'; Calls = @('updatePresentationSettings') },
    @{ Method = 'saveCurrentPresentationSettings'; Calls = @('savePresentationSettings') },
    @{ Method = 'updateWindowPlacement'; Calls = @('updatePresentationSettings') },
    @{ Method = 'decideClose'; Calls = @('decideClose') }
)
$loadAndStartBody = Get-CppBlock `
    -Source $frontendBridgeSource `
    -SignaturePattern '^[ \t]*void[ \t]+WindowsFrontendBridge::loadAndStart[ \t]*\(' `
    -Description 'WindowsFrontendBridge::loadAndStart'
Assert-SourcePattern `
    -Source $loadAndStartBody `
    -Pattern 'runtime_\s*->\s*enter\s*\(' `
    -Description 'WindowsFrontendBridge::loadAndStart enters the App-owned runtime'
foreach ($bridgeRoute in $bridgeSessionRoutes) {
    $methodSignature =
        '^[ \t]*(?:\[\[nodiscard\]\][ \t]*)?' +
        '(?:[A-Za-z_][A-Za-z0-9_:<>,&*]*[ \t]+)*' +
        [Regex]::Escape($bridgeRoute.Method) + '[ \t]*\('
    $bridgeMethodBody = Get-CppBlock `
        -Source $frontendBridgeSource `
        -SignaturePattern (
            $methodSignature.Replace(
                [Regex]::Escape($bridgeRoute.Method),
                'WindowsFrontendBridge::' + [Regex]::Escape($bridgeRoute.Method)
            )
        ) `
        -Description "WindowsFrontendBridge::$($bridgeRoute.Method)"
    foreach ($sessionCall in $bridgeRoute.Calls) {
        Assert-SourcePattern `
            -Source $bridgeMethodBody `
            -Pattern (
                'runtime_\s*->\s*session\s*\(\s*\)\s*\.\s*' +
                [Regex]::Escape($sessionCall) + '\s*\('
            ) `
            -Description (
                "WindowsFrontendBridge::$($bridgeRoute.Method) delegates to " +
                "ManagementSession::$sessionCall"
            )
    }
}

$uiMutationRoutes = @(
    @{ Method = 'SelectDestination'; BridgeCall = 'selectDestination' },
    @{ Method = 'UpdateDraftFromControls'; BridgeCall = 'updateDraft' },
    @{ Method = 'SaveAndApplyDraft'; BridgeCall = 'saveAndApply' },
    @{ Method = 'DiscardDraft'; BridgeCall = 'discardDraft' },
    @{ Method = 'StartManualUnlockTest'; BridgeCall = 'startManualUnlock' },
    @{ Method = 'RepairStartup'; BridgeCall = 'repairStartup' },
    @{ Method = 'ReloadSettings'; BridgeCall = 'reload' },
    @{ Method = 'ResetSettings'; BridgeCall = 'reset' },
    @{ Method = 'OpenStartupSettings'; BridgeCall = 'openStartupSystemSettings' },
    @{ Method = 'ToggleSidebarPreference'; BridgeCall = 'updateSidebarPreference' },
    @{ Method = 'UpdateSidebarWidth'; BridgeCall = 'updateSidebarPreference' },
    @{ Method = 'CommitSidebarWidth'; BridgeCall = 'saveCurrentPresentationSettings' }
)
foreach ($uiMutationRoute in $uiMutationRoutes) {
    $methodBody = Get-CppBlock `
        -Source $codeBehindSource `
        -SignaturePattern (
            '(?:bool|void)\s+MainWindow::' + [Regex]::Escape($uiMutationRoute.Method) +
            '\s*\('
        ) `
        -Description "MainWindow::$($uiMutationRoute.Method)"
    Assert-SourcePattern `
        -Source $methodBody `
        -Pattern (
            'frontendBridge_\s*->\s*' +
            [Regex]::Escape($uiMutationRoute.BridgeCall) + '\s*\('
        ) `
        -Description (
            "MainWindow::$($uiMutationRoute.Method) routes mutation through " +
            "WindowsFrontendBridge::$($uiMutationRoute.BridgeCall)"
        )
}

foreach ($forbiddenViewDependency in @(
    'opa::management::ManagementSession',
    'opa::windows::WindowsSettingsStore',
    'opa::windows::WindowsStartupRegistration',
    'opa::windows::WindowsLastResultStore',
    '\bsession_\b',
    '\bsettingsStore_\b',
    '\bstartupRegistration_\b',
    '\blastResultStore_\b'
)) {
    if ([Regex]::IsMatch(
        $codeBehindSource,
        $forbiddenViewDependency,
        [Text.RegularExpressions.RegexOptions]::Singleline
    )) {
        throw (
            'MainWindow view code must route state mutations through ' +
            "WindowsFrontendBridge; found forbidden dependency $forbiddenViewDependency."
        )
    }
}

$allAutomationIds = @(
    $xaml.SelectNodes('//@AutomationProperties.AutomationId') |
        ForEach-Object { $_.Value }
)
if (@($allAutomationIds | Where-Object {
    [String]::IsNullOrWhiteSpace($_)
}).Count -ne 0) {
    throw 'Every declared AutomationId must be non-empty.'
}
if (@($allAutomationIds | Select-Object -Unique).Count -ne
    $allAutomationIds.Count) {
    throw 'AutomationId values must be globally unique in the management window.'
}

$interactiveSurfaceControls = @(
    $xaml.SelectNodes(
        '//*[@x:Name="PageSurface"]//*[' +
        'self::ui:Button or self::ui:PasswordBox or self::ui:ToggleSwitch or ' +
        'self::ui:NumberBox or self::ui:ComboBox or self::ui:InfoBar or ' +
        'self::ui:Expander or self::ui:ProgressRing or self::ui:TextBox] | ' +
        '//*[@x:Name="DraftRegion"]//*[' +
        'self::ui:Button or self::ui:ProgressRing]',
        $xamlNamespace
    )
)
foreach ($control in $interactiveSurfaceControls) {
    $automationId = $control.GetAttribute('AutomationProperties.AutomationId')
    if ([String]::IsNullOrWhiteSpace($automationId)) {
        throw "$($control.LocalName) in a management surface lacks an AutomationId."
    }

    $accessibleName = $control.GetAttribute('AutomationProperties.Name')
    if ([String]::IsNullOrWhiteSpace($accessibleName)) {
        foreach ($fallbackAttribute in @('Title', 'Header', 'Content')) {
            $accessibleName = $control.GetAttribute($fallbackAttribute)
            if (-not [String]::IsNullOrWhiteSpace($accessibleName)) {
                break
            }
        }
    }
    if ([String]::IsNullOrWhiteSpace($accessibleName)) {
        throw (
            "$($control.LocalName) $automationId lacks an accessible name, " +
            'header, title, or text content.'
        )
    }
}

$visualStateGroups = @(
    $xaml.SelectNodes(
        '//ui:VisualStateManager.VisualStateGroups/ui:VisualStateGroup',
        $xamlNamespace
    )
)
if ($visualStateGroups.Count -eq 0) {
    throw 'The shell must declare a VisualStateGroup for adaptive layout.'
}
$visualStates = @(
    $xaml.SelectNodes(
        '//ui:VisualStateManager.VisualStateGroups/ui:VisualStateGroup/ui:VisualState',
        $xamlNamespace
    )
)
if ($visualStates.Count -lt 2) {
    throw 'The shell adaptive layout must declare at least two VisualState elements.'
}

$themeResourceAttributes = @(
    $xaml.SelectNodes('//@*') |
        Where-Object { $_.Value -match '\{ThemeResource(?:\s|\})' }
)
if ($themeResourceAttributes.Count -eq 0) {
    throw 'The shell must use WinUI ThemeResource values for system fallback styling.'
}

$forbiddenNamespacePattern = '(?i)CommunityToolkit|(?:^|[;:/])toolkit|clr-namespace:'
$forbiddenNamespaceDeclarations = @(
    $xaml.SelectNodes('//*') |
        ForEach-Object { @($_.Attributes) } |
        Where-Object {
            ($_.Prefix -eq 'xmlns' -or $_.Name -eq 'xmlns') -and
            $_.Value -match $forbiddenNamespacePattern
        }
)
if ($forbiddenNamespaceDeclarations.Count -ne 0) {
    throw 'The native WinUI shell must not declare Toolkit or CLR XAML namespaces.'
}

$forbiddenElements = @(
    $xaml.SelectNodes('//*') |
        Where-Object {
            $_.LocalName -in @('WebView', 'WebView2', 'SwapChainPanel') -or
            $_.NamespaceURI -match $forbiddenNamespacePattern
        }
)
if ($forbiddenElements.Count -ne 0) {
    $names = @($forbiddenElements | ForEach-Object { $_.Name }) -join ', '
    throw "The native WinUI shell contains a forbidden managed/web/custom surface: $names"
}

[xml]$project = Get-Content -Raw -Encoding UTF8 -LiteralPath $resolvedProjectPath
$projectNamespace = New-Object Xml.XmlNamespaceManager($project.NameTable)
$projectNamespace.AddNamespace('msb', 'http://schemas.microsoft.com/developer/msbuild/2003')

$pageItems = @(
    $project.SelectNodes('//msb:Page[@Include]', $projectNamespace) |
        ForEach-Object { $_.Include.Replace('/', '\') }
)
$mainWindowPages = @(
    $pageItems |
        Where-Object {
            $_.EndsWith('app\MainWindow.xaml', [StringComparison]::OrdinalIgnoreCase)
        }
)
if ($mainWindowPages.Count -ne 1) {
    throw 'The production project must compile app\MainWindow.xaml as exactly one Page item.'
}

$compileItems = @(
    $project.SelectNodes('//msb:ClCompile[@Include]', $projectNamespace) |
        ForEach-Object { $_.Include.Replace('/', '\') }
)
$forbiddenLegacySources = @(
    'platform\windows\management_window_windows.cpp',
    'platform\windows\management_renderer_windows.cpp',
    'platform\windows\management_layout_windows.cpp'
)
foreach ($forbiddenSource in $forbiddenLegacySources) {
    if ($compileItems | Where-Object {
        $_.EndsWith($forbiddenSource, [StringComparison]::OrdinalIgnoreCase)
    }) {
        throw "The WinUI production project must not compile legacy UI source: $forbiddenSource"
    }
}

$projectItems = @($project.SelectNodes('//*[@Include]'))
$managedSourcePattern = '(?i)\.(?:cs|vb|fs|csproj|vbproj|fsproj)$'
$managedItems = @(
    $projectItems |
        Where-Object { $_.Include -match $managedSourcePattern }
)
if ($managedItems.Count -ne 0) {
    $managedIncludes = @($managedItems | ForEach-Object { $_.Include }) -join ', '
    throw (
        'The native WinUI production project includes managed source or a ' +
        "managed project: $managedIncludes"
    )
}

$managedProperties = @(
    $project.SelectNodes(
        '//msb:CLRSupport | //msb:UseWPF | //msb:UseWindowsForms | ' +
        '//msb:ManagedAssembly | //msb:TargetFramework | //msb:TargetFrameworkVersion',
        $projectNamespace
    ) |
        Where-Object {
            -not [String]::IsNullOrWhiteSpace($_.InnerText) -and
            $_.InnerText -notmatch '^(?i:false|none)$'
        }
)
if ($managedProperties.Count -ne 0) {
    $propertyNames = @($managedProperties | ForEach-Object { $_.Name }) -join ', '
    throw "The native WinUI production project enables managed UI properties: $propertyNames"
}

$assemblyReferences = @(
    $project.SelectNodes('//msb:Reference', $projectNamespace)
)
if ($assemblyReferences.Count -ne 0) {
    throw 'The native WinUI production project must not include managed assembly Reference items.'
}

$forbiddenPackageReferences = @(
    $project.SelectNodes('//msb:PackageReference[@Include]', $projectNamespace) |
        Where-Object {
            $_.Include -match '(?i)CommunityToolkit|Microsoft\.NET|WindowsForms|WPF'
        }
)
if ($forbiddenPackageReferences.Count -ne 0) {
    $packageNames = @(
        $forbiddenPackageReferences |
            ForEach-Object { $_.Include }
    ) -join ', '
    throw (
        'The native WinUI production project includes a forbidden managed ' +
        "UI package: $packageNames"
    )
}

$showManagementWindowBody = Get-CppBlock `
    -Source $appCodeBehindSource `
    -SignaturePattern 'void\s+App::ShowManagementWindow\s*\([^)]*\)' `
    -Description 'App::ShowManagementWindow'
$activateIndex = $showManagementWindowBody.IndexOf('window_.Activate()')
$hideResidentIndex = $showManagementWindowBody.IndexOf(
    'runtimeState_->hideResidentSurface()'
)
if ($activateIndex -lt 0 -or $hideResidentIndex -le $activateIndex) {
    throw 'Resident Surface must remain available until the Management Window activates successfully.'
}
Assert-SourcePattern `
    -Source $showManagementWindowBody `
    -Pattern 'catch\s*\(\.\.\.\).*wasResident.*lifecycle\.enterResidentMode' `
    -Description 'Resident reopen lifecycle rollback after activation failure'

$completeWindowCloseBody = Get-CppBlock `
    -Source $codeBehindSource `
    -SignaturePattern 'void\s+MainWindow::CompleteWindowClose\s*\([^)]*\)\s*noexcept' `
    -Description 'MainWindow::CompleteWindowClose'
Assert-SourcePattern `
    -Source $completeWindowCloseBody `
    -Pattern 'CloseDisposition::Resident[\s\S]*?AppWindow\s*\(\s*\)\s*\.\s*Hide\s*\(\s*\)' `
    -Description 'Resident close hides and retains the WinUI Window host'

$closeForShutdownBody = Get-CppBlock `
    -Source $codeBehindSource `
    -SignaturePattern 'void\s+MainWindow::CloseForApplicationShutdown\s*\(\s*\)\s*noexcept' `
    -Description 'MainWindow::CloseForApplicationShutdown'
Assert-SourcePattern `
    -Source $closeForShutdownBody `
    -Pattern 'AppWindow\s*\(\s*\)\s*\.\s*Hide\s*\(\s*\)' `
    -Description 'application shutdown hides and retains the WinUI Window host'
if ($closeForShutdownBody -match '(?<![A-Za-z])Close\s*\(\s*\)') {
    throw (
        'Application shutdown must retain the last WinUI Window until ' +
        'Application::Exit runs.'
    )
}

$beginShutdownBody = Get-CppBlock `
    -Source $appCodeBehindSource `
    -SignaturePattern 'void\s+beginShutdown\s*\(\s*\)\s*noexcept' `
    -Description 'RuntimeState::beginShutdown'
Assert-SourcePattern `
    -Source $beginShutdownBody `
    -Pattern 'sleep_for\s*\(\s*std::chrono::seconds\s*\(\s*2\s*\)\s*\)' `
    -Description 'two-second application shutdown watchdog'
Assert-SourcePattern `
    -Source $beginShutdownBody `
    -Pattern 'operationsDrained\.load\s*\(\s*std::memory_order_acquire\s*\).*recordTimeout.*TerminateProcess' `
    -Description 'post-deadline timeout recording followed by unconditional process termination'
if ($beginShutdownBody -match '\b1990ms\b') {
    throw 'Application shutdown must not record a timeout before the two-second deadline.'
}

$windowSubclassBody = Get-CppBlock `
    -Source $codeBehindSource `
    -SignaturePattern 'LRESULT\s+CALLBACK\s+MinimumWindowSizeSubclass\s*\([^)]*\)\s*noexcept' `
    -Description 'MinimumWindowSizeSubclass'
$windowQueryIndex = $windowSubclassBody.IndexOf('WM_QUERYENDSESSION')
$windowEndIndex = $windowSubclassBody.IndexOf('WM_ENDSESSION')
$windowShutdownIndex = $windowSubclassBody.IndexOf('RequestSystemShutdown()')
if ($windowQueryIndex -lt 0 -or $windowEndIndex -le $windowQueryIndex -or
    $windowShutdownIndex -le $windowEndIndex) {
    throw 'Management Window shutdown must wait for confirmed WM_ENDSESSION.'
}
Assert-SourcePattern `
    -Source $codeBehindSource `
    -Pattern 'SetWindowSubclass\s*\(\s*window\s*,\s*MinimumWindowSizeSubclass\s*,\s*reinterpret_cast<UINT_PTR>\s*\(\s*this\s*\)\s*,\s*reinterpret_cast<DWORD_PTR>\s*\(\s*this\s*\)\s*\)' `
    -Description 'Management Window subclass instance context registration'
Assert-SourcePattern `
    -Source $windowSubclassBody `
    -Pattern 'WM_ACTIVATE\s*\|\|\s*message\s*==\s*WM_SETFOCUS.*referenceData.*HandleNativeWindowActivation' `
    -Description 'setup password-focus retry after native keyboard focus'

$residentShutdownBody = Get-CppBlock `
    -Source $residentSurfaceSource `
    -SignaturePattern 'LRESULT\s+TaskbarListenerWindowProcImpl\s*\([^)]*\)' `
    -Description 'TaskbarListenerWindowProcImpl'
$residentQueryIndex = $residentShutdownBody.IndexOf('WM_QUERYENDSESSION')
$residentEndIndex = $residentShutdownBody.IndexOf('WM_ENDSESSION')
$residentShutdownIndex = $residentShutdownBody.IndexOf(
    'actions.systemShutdown'
)
if ($residentQueryIndex -lt 0 -or $residentEndIndex -le $residentQueryIndex -or
    $residentShutdownIndex -le $residentEndIndex) {
    throw 'Resident Surface shutdown must wait for confirmed WM_ENDSESSION.'
}

Assert-SourcePattern `
    -Source $residentSurfaceSource `
    -Pattern 'menuOwner\s*=\s*state->taskbarListener.*TrackPopupMenuEx\s*\([^;]*menuOwner' `
    -Description 'top-level Resident Surface popup-menu owner'
Assert-SourcePattern `
    -Source $residentSurfaceSource `
    -Pattern '\bNIIF_NOSOUND\b' `
    -Description 'silent Resident Surface background notifications'
Assert-SourcePattern `
    -Source $residentSurfaceSource `
    -Pattern '\bNIN_BALLOONUSERCLICK\b.*openManagementWindow' `
    -Description 'Resident Surface notification click activation'

Assert-SourcePattern `
    -Source $launchRoutingSmokeSource `
    -Pattern 'if\s*\(\s*\$LoginUnlock\s*\)\s*\{.*plaintext-risk-acknowledged.*acknowledged-v1' `
    -Description 'Login Unlock smoke fixture plaintext-risk acknowledgement'
Assert-SourcePattern `
    -Source $launchRoutingSmokeSource `
    -Pattern 'finally\s*\{.*Remove-Item\s+-LiteralPath\s+\$plaintextRiskAcknowledgementPath' `
    -Description 'Login Unlock smoke fixture acknowledgement cleanup'
Assert-SourcePattern `
    -Source $launchRoutingSmokeSource `
    -Pattern 'Refusing to smoke a staging directory containing \$runtimeData.*plaintext-risk-acknowledged' `
    -Description 'launch-routing staging runtime-data rejection'

Write-Output 'Windows WinUI shell contract passed.'
