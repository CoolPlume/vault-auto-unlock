[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$StagingPath,

    [ValidateRange(500, 10000)]
    [int]$ObservationMilliseconds = 1200
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$windowTitle = 'Vault Auto Unlock'
$overviewDestination = ([char[]]@(0x6982, 0x89C8)) -join ''
$automaticUnlockDestination =
    ([char[]]@(0x81EA, 0x52A8, 0x89E3, 0x9501)) -join ''
$navigationAutomationIds = @(
    'OverviewNavigationItem',
    'AutomaticUnlockNavigationItem',
    'ResidentModeNavigationItem',
    'DiagnosticsNavigationItem'
)
$compatibilityAdvisoryTitle =
    (([char[]]@(0x6B64)) -join '') + ' Windows ' +
    (([char[]]@(0x7248, 0x672C, 0x5C1A, 0x672A, 0x9A8C, 0x8BC1)) -join '')
$closeChoiceExitText =
    ([char[]]@(0x9000, 0x51FA, 0x7A0B, 0x5E8F)) -join ''

if ($env:OS -ne 'Windows_NT') {
    throw 'The Windows launch-routing smoke test requires Windows.'
}

function Get-FullPath {
    param([Parameter(Mandatory = $true)] [string]$Path)

    return [IO.Path]::GetFullPath($Path).TrimEnd('\', '/')
}

function Assert-ChildPath {
    param(
        [Parameter(Mandatory = $true)] [string]$Path,
        [Parameter(Mandatory = $true)] [string]$Root
    )

    $resolvedPath = Get-FullPath $Path
    $resolvedRoot = Get-FullPath $Root
    $prefix = $resolvedRoot + [IO.Path]::DirectorySeparatorChar
    if (-not $resolvedPath.StartsWith(
        $prefix,
        [StringComparison]::OrdinalIgnoreCase
    )) {
        throw "Disposable path must remain under ${resolvedRoot}: $resolvedPath"
    }
}

function Assert-Condition {
    param(
        [Parameter(Mandatory = $true)] [bool]$Condition,
        [Parameter(Mandatory = $true)] [string]$Message
    )

    if (-not $Condition) {
        throw $Message
    }
}

$nativeSource = @"
using System;
using System.Runtime.InteropServices;

public static class OpaLaunchRoutingNative
{
    private delegate bool EnumWindowsProc(IntPtr window, IntPtr parameter);

    [DllImport("user32.dll")]
    private static extern bool EnumWindows(
        EnumWindowsProc callback,
        IntPtr parameter);

    [DllImport("user32.dll")]
    private static extern uint GetWindowThreadProcessId(
        IntPtr window,
        out uint processId);

    [DllImport("user32.dll")]
    private static extern bool IsWindowVisible(IntPtr window);

    public static int[] CountTopLevelWindows(uint targetProcessId)
    {
        int total = 0;
        int visible = 0;
        EnumWindows((window, parameter) =>
        {
            uint processId;
            GetWindowThreadProcessId(window, out processId);
            if (processId == targetProcessId)
            {
                total++;
                if (IsWindowVisible(window))
                {
                    visible++;
                }
            }
            return true;
        }, IntPtr.Zero);
        return new int[] { total, visible };
    }
}
"@

Add-Type -TypeDefinition $nativeSource
Add-Type -AssemblyName UIAutomationClient

function New-AppProcess {
    param(
        [Parameter(Mandatory = $true)] [string]$Executable,
        [string]$Arguments = '',
        [switch]$RedirectOutput
    )

    $start = [Diagnostics.ProcessStartInfo]::new()
    $start.FileName = $Executable
    $start.Arguments = $Arguments
    $start.WorkingDirectory = Split-Path -Parent $Executable
    $start.UseShellExecute = $false
    $start.RedirectStandardOutput = $RedirectOutput
    $start.RedirectStandardError = $RedirectOutput
    return [Diagnostics.Process]::Start($start)
}

function Stop-TestProcess {
    param([Diagnostics.Process]$Process)

    if ($null -eq $Process) {
        return
    }
    try {
        $Process.Refresh()
        if (-not $Process.HasExited) {
            $Process.Kill()
            [void]$Process.WaitForExit(5000)
        }
    }
    catch {
        Write-Warning "Could not stop smoke process $($Process.Id): $($_.Exception.Message)"
    }
}

function Get-LaunchAutomationState {
    param(
        [IntPtr]$Window,
        [Parameter(Mandatory = $true)] [string]$HeadingAutomationId
    )

    $errors = [Collections.Generic.List[string]]::new()
    try {
        $root = [Windows.Automation.AutomationElement]::FromHandle($Window)
    }
    catch {
        return [pscustomobject]@{
            Valid = $false
            Errors = @("Could not create the UIA root: $($_.Exception.Message)")
            Heading = ''
            SelectedIds = @()
            VisibleNames = @()
        }
    }
    if ($null -eq $root) {
        return [pscustomobject]@{
            Valid = $false
            Errors = @('The UIA root is unavailable.')
            Heading = ''
            SelectedIds = @()
            VisibleNames = @()
        }
    }

    try {
        $elements = $root.FindAll(
            [Windows.Automation.TreeScope]::Descendants,
            [Windows.Automation.Condition]::TrueCondition
        )
    }
    catch {
        return [pscustomobject]@{
            Valid = $false
            Errors = @("Could not enumerate the UIA tree: $($_.Exception.Message)")
            Heading = ''
            SelectedIds = @()
            VisibleNames = @()
        }
    }

    $visibleNames = [Collections.Generic.List[string]]::new()
    $matches = @{}
    foreach ($automationId in @($navigationAutomationIds) + $HeadingAutomationId) {
        $matches[$automationId] = [Collections.Generic.List[object]]::new()
    }
    foreach ($element in $elements) {
        try {
            $current = $element.Current
            if (-not $current.IsOffscreen) {
                if (-not [String]::IsNullOrWhiteSpace($current.Name)) {
                    [void]$visibleNames.Add($current.Name)
                }
                if ($matches.ContainsKey($current.AutomationId)) {
                    [void]$matches[$current.AutomationId].Add($element)
                }
            }
        }
        catch {
            # An element may disappear while the tree is being sampled.
        }
    }

    $heading = ''
    $headingElements = $matches[$HeadingAutomationId]
    if ($headingElements.Count -ne 1) {
        [void]$errors.Add(
            "Expected one visible $HeadingAutomationId element; found " +
            "$($headingElements.Count)."
        )
    }
    else {
        try {
            $heading = [string]$headingElements[0].Current.Name
        }
        catch {
            [void]$errors.Add(
                "Could not inspect ${HeadingAutomationId}: $($_.Exception.Message)"
            )
        }
    }

    $selectedIds = [Collections.Generic.List[string]]::new()
    foreach ($automationId in $navigationAutomationIds) {
        $navigationElements = $matches[$automationId]
        if ($navigationElements.Count -ne 1) {
            [void]$errors.Add(
                "Expected one visible $automationId element; found " +
                "$($navigationElements.Count)."
            )
            continue
        }
        try {
            $patternObject = $navigationElements[0].GetCurrentPattern(
                [Windows.Automation.SelectionItemPattern]::Pattern
            )
            $pattern = [Windows.Automation.SelectionItemPattern]$patternObject
            if ($pattern.Current.IsSelected) {
                [void]$selectedIds.Add($automationId)
            }
        }
        catch {
            [void]$errors.Add(
                "$automationId does not expose SelectionItemPattern: " +
                $_.Exception.Message
            )
        }
    }
    if ($selectedIds.Count -ne 1) {
        [void]$errors.Add(
            "Expected exactly one selected destination; found $($selectedIds.Count)."
        )
    }

    return [pscustomobject]@{
        Valid = $errors.Count -eq 0
        Errors = @($errors)
        Heading = $heading
        SelectedIds = @($selectedIds)
        VisibleNames = @($visibleNames)
    }
}

function Invoke-CloseChoiceExit {
    param(
        [Parameter(Mandatory = $true)] [Diagnostics.Process]$Process,
        [Parameter(Mandatory = $true)] [IntPtr]$Window,
        [Parameter(Mandatory = $true)] [string]$Label
    )

    Assert-Condition (
        $Process.CloseMainWindow()
    ) "$Label rejected a normal close request."
    $deadline = [DateTime]::UtcNow.AddSeconds(5)
    $lastError = 'The Close Choice did not expose its exit button.'
    $invoked = $false
    do {
        $Process.Refresh()
        Assert-Condition (
            -not $Process.HasExited
        ) "$Label exited without presenting the default Close Choice."
        try {
            $root = [Windows.Automation.AutomationElement]::FromHandle($Window)
            $elements = $root.FindAll(
                [Windows.Automation.TreeScope]::Descendants,
                [Windows.Automation.Condition]::TrueCondition
            )
            $matches = [Collections.Generic.List[object]]::new()
            foreach ($element in $elements) {
                try {
                    $current = $element.Current
                    if (-not $current.IsOffscreen -and
                        $current.ControlType -eq
                            [Windows.Automation.ControlType]::Button -and
                        $current.Name -ceq $closeChoiceExitText) {
                        [void]$matches.Add($element)
                    }
                }
                catch {
                    # The dialog tree may change while it opens.
                }
            }
            if ($matches.Count -gt 1) {
                throw "Expected one Close Choice exit button; found $($matches.Count)."
            }
            if ($matches.Count -eq 1) {
                $patternObject = $matches[0].GetCurrentPattern(
                    [Windows.Automation.InvokePattern]::Pattern
                )
                ([Windows.Automation.InvokePattern]$patternObject).Invoke()
                $invoked = $true
                break
            }
        }
        catch {
            $lastError = $_.Exception.Message
        }
        Start-Sleep -Milliseconds 100
    } while ([DateTime]::UtcNow -lt $deadline)

    Assert-Condition $invoked "$Label Close Choice failed: $lastError"
    Assert-Condition (
        $Process.WaitForExit(5000)
    ) "$Label did not exit after the Close Choice selected Exit."
    Assert-Condition (
        $Process.ExitCode -eq 0
    ) "$Label returned a nonzero exit code."
}

function Invoke-VisibleMode {
    param(
        [Parameter(Mandatory = $true)] [string]$Executable,
        [Parameter(Mandatory = $true)] [string]$Label,
        [string]$Arguments = '',
        [Parameter(Mandatory = $true)] [string]$ExpectedDestination,
        [Parameter(Mandatory = $true)] [string]$ExpectedDestinationId,
        [Parameter(Mandatory = $true)] [string]$ExpectedHeadingAutomationId,
        [Parameter(Mandatory = $true)] [bool]$ExpectAdvisory,
        [Parameter(Mandatory = $true)]
        [AllowEmptyCollection()]
        [Collections.Generic.List[Diagnostics.Process]]$Processes
    )

    $process = New-AppProcess -Executable $Executable -Arguments $Arguments
    [void]$Processes.Add($process)
    $deadline = [DateTime]::UtcNow.AddSeconds(10)
    do {
        Start-Sleep -Milliseconds 100
        $process.Refresh()
    } while (-not $process.HasExited -and
        $process.MainWindowHandle -eq 0 -and
        [DateTime]::UtcNow -lt $deadline)

    Assert-Condition (-not $process.HasExited) "$Label exited before showing a window."
    Assert-Condition ($process.MainWindowHandle -ne 0) "$Label did not show a window."
    if ($process.MainWindowTitle -ne $windowTitle) {
        $actualTitleCodePoints = [String]::Join(',', @(
            $process.MainWindowTitle.ToCharArray() |
                ForEach-Object { [int]$_ }
        ))
        $expectedTitleCodePoints = [String]::Join(',', @(
            $windowTitle.ToCharArray() |
                ForEach-Object { [int]$_ }
        ))
        throw (
            "$Label showed an unexpected window title: " +
            "'$($process.MainWindowTitle)' [$actualTitleCodePoints], " +
            "expected '$windowTitle' [$expectedTitleCodePoints]."
        )
    }

    $automationDeadline = [DateTime]::UtcNow.AddSeconds(5)
    do {
        $automationState = Get-LaunchAutomationState `
            -Window $process.MainWindowHandle `
            -HeadingAutomationId $ExpectedHeadingAutomationId
        $advisoryVisible =
            $automationState.VisibleNames -contains $compatibilityAdvisoryTitle
        $destinationMatches =
            $automationState.Valid -and
            $automationState.Heading -ceq $ExpectedDestination -and
            $automationState.SelectedIds.Count -eq 1 -and
            $automationState.SelectedIds[0] -ceq $ExpectedDestinationId
        if (-not $destinationMatches -or
            $advisoryVisible -ne $ExpectAdvisory) {
            Start-Sleep -Milliseconds 100
        }
    } while ((-not $destinationMatches -or
        $advisoryVisible -ne $ExpectAdvisory) -and
        [DateTime]::UtcNow -lt $automationDeadline)
    Assert-Condition (
        $automationState.Valid
    ) "$Label exposed an invalid UIA shell: $(@($automationState.Errors) -join ' ')"
    Assert-Condition (
        $automationState.Heading -ceq $ExpectedDestination
    ) "$Label page heading did not match the expected launch destination."
    Assert-Condition (
        $automationState.SelectedIds.Count -eq 1 -and
        $automationState.SelectedIds[0] -ceq $ExpectedDestinationId
    ) "$Label did not select the expected launch destination."
    Assert-Condition (
        $advisoryVisible -eq $ExpectAdvisory
    ) "$Label compatibility advisory visibility was incorrect."

    Invoke-CloseChoiceExit `
        -Process $process `
        -Window $process.MainWindowHandle `
        -Label $Label

    return [pscustomobject]@{
        Mode = $Label
        Host = 'WinUI'
        VisibleWindows = 1
        Exit = 0
        Advisory = $advisoryVisible
        CloseChoice = 'exit'
    }
}

function Invoke-HeadlessMode {
    param(
        [Parameter(Mandatory = $true)] [string]$Executable,
        [Parameter(Mandatory = $true)] [string]$Arguments,
        [Parameter(Mandatory = $true)] [int]$ExpectedExitCode,
        [Parameter(Mandatory = $true)] [bool]$ExpectAdvisory,
        [string]$ExpectedStandardOutput = '',
        [switch]$RequireSilentStandardError,
        [string]$HostKind = 'Headless',
        [Parameter(Mandatory = $true)]
        [AllowEmptyCollection()]
        [Collections.Generic.List[Diagnostics.Process]]$Processes
    )

    $process = New-AppProcess `
        -Executable $Executable `
        -Arguments $Arguments `
        -RedirectOutput
    [void]$Processes.Add($process)
    $deadline = [DateTime]::UtcNow.AddSeconds(15)
    $windowObserved = $false
    do {
        if (-not $process.HasExited) {
            $windowCounts = [OpaLaunchRoutingNative]::CountTopLevelWindows(
                [uint32]$process.Id
            )
            if ($windowCounts[0] -ne 0) {
                $windowObserved = $true
            }
        }
        if (-not $process.HasExited) {
            Start-Sleep -Milliseconds 20
        }
    } while (-not $process.HasExited -and [DateTime]::UtcNow -lt $deadline)

    Assert-Condition $process.HasExited "$Arguments did not terminate."
    $rawStandardOutput = $process.StandardOutput.ReadToEnd()
    $rawStandardError = $process.StandardError.ReadToEnd()
    $standardOutput = $rawStandardOutput.Trim()
    $standardError = $rawStandardError.Trim()
    Assert-Condition (-not $windowObserved) "$Arguments created a top-level window."
    Assert-Condition (
        $process.ExitCode -eq $ExpectedExitCode
    ) "$Arguments returned exit code $($process.ExitCode), expected $ExpectedExitCode."
    Assert-Condition (
        $standardOutput -eq $ExpectedStandardOutput
    ) "$Arguments changed its standard-output contract."
    if ($RequireSilentStandardError) {
        Assert-Condition (
            [String]::IsNullOrEmpty($rawStandardError)
        ) "$Arguments wrote to standard error on a silent startup path."
    }

    $advisoryVisible = $standardError -match 'validated compatibility baseline'
    Assert-Condition (
        $advisoryVisible -eq $ExpectAdvisory
    ) "$Arguments compatibility advisory output was incorrect."

    return [pscustomobject]@{
        Mode = $Arguments
        Host = $HostKind
        VisibleWindows = 0
        Exit = $process.ExitCode
        Advisory = $advisoryVisible
    }
}

function Write-StartupFixture {
    param(
        [Parameter(Mandatory = $true)] [string]$Path,
        [Parameter(Mandatory = $true)] [bool]$LoginUnlock,
        [Parameter(Mandatory = $true)] [bool]$ResidentStartup
    )

    $password = if ($LoginUnlock) {
        [Guid]::NewGuid().ToString('N')
    }
    else {
        ''
    }
    $content = @"
[Credential]
Password=$password

[Startup]
LoginUnlock=$($LoginUnlock.ToString().ToLowerInvariant())
ResidentStartup=$($ResidentStartup.ToString().ToLowerInvariant())
DelaySeconds=180
TimeoutSeconds=10

[Window]
ClosePreference=ask
SidebarForm=expanded
"@
    [IO.File]::WriteAllText(
        $Path,
        $content,
        [Text.UTF8Encoding]::new($false)
    )
    $plaintextRiskAcknowledgementPath = Join-Path (
        Split-Path -Parent $Path
    ) 'plaintext-risk-acknowledged'
    if ($LoginUnlock) {
        [IO.File]::WriteAllText(
            $plaintextRiskAcknowledgementPath,
            "acknowledged-v1`r`n",
            [Text.UTF8Encoding]::new($false)
        )
    }
    $password = $null
    $content = $null
}

function Invoke-StartupMode {
    param(
        [Parameter(Mandatory = $true)] [string]$Executable,
        [Parameter(Mandatory = $true)] [string]$Label,
        [Parameter(Mandatory = $true)] [bool]$LoginUnlock,
        [Parameter(Mandatory = $true)] [bool]$ResidentStartup,
        [Parameter(Mandatory = $true)] [bool]$ExpectRunning,
        [Parameter(Mandatory = $true)] [int]$ObservationDelay,
        [string]$Arguments = 'startup',
        [Parameter(Mandatory = $true)]
        [AllowEmptyCollection()]
        [Collections.Generic.List[Diagnostics.Process]]$Processes
    )

    $settingsPath = Join-Path (Split-Path -Parent $Executable) 'settings.ini'
    $plaintextRiskAcknowledgementPath = Join-Path (
        Split-Path -Parent $Executable
    ) 'plaintext-risk-acknowledged'
    Write-StartupFixture `
        -Path $settingsPath `
        -LoginUnlock $LoginUnlock `
        -ResidentStartup $ResidentStartup

    $process = $null
    try {
        $process = New-AppProcess `
            -Executable $Executable `
            -Arguments $Arguments `
            -RedirectOutput
        [void]$Processes.Add($process)
        $standardOutputTask = $process.StandardOutput.ReadToEndAsync()
        $standardErrorTask = $process.StandardError.ReadToEndAsync()
        $maximumTopLevelWindows = 0
        $maximumVisibleWindows = 0
        $observationDeadline =
            [DateTime]::UtcNow.AddMilliseconds($ObservationDelay)
        do {
            $process.Refresh()
            if (-not $process.HasExited) {
                $sample = [OpaLaunchRoutingNative]::CountTopLevelWindows(
                    [uint32]$process.Id
                )
                $maximumTopLevelWindows = [Math]::Max(
                    $maximumTopLevelWindows,
                    $sample[0]
                )
                $maximumVisibleWindows = [Math]::Max(
                    $maximumVisibleWindows,
                    $sample[1]
                )
            }
            if ([DateTime]::UtcNow -lt $observationDeadline) {
                Start-Sleep -Milliseconds 20
            }
        } while ([DateTime]::UtcNow -lt $observationDeadline)
        $process.Refresh()
        $running = -not $process.HasExited
        Assert-Condition (
            $running -eq $ExpectRunning
        ) "$Label had the wrong application lifetime."

        Assert-Condition (
            $maximumVisibleWindows -eq 0
        ) "$Label showed a Management Window."
        $expectUiHost = $ResidentStartup -or $Arguments -eq 'tray'
        if ($expectUiHost) {
            Assert-Condition (
                $maximumTopLevelWindows -gt 0
            ) "$Label did not create its hidden WinUI host."
        }
        else {
            Assert-Condition (
                $maximumTopLevelWindows -eq 0
            ) "$Label created a top-level UI host on a headless path."
        }

        $exitCode = if ($running) {
            'owned-by-host'
        }
        else {
            Assert-Condition (
                $process.ExitCode -eq 0
            ) "$Label returned a nonzero exit code."
            '0'
        }

        if ($running) {
            Stop-TestProcess $process
            $process.Refresh()
            Assert-Condition (
                $process.HasExited
            ) "$Label could not be stopped after its observation window."
        }
        $standardOutput = $standardOutputTask.GetAwaiter().GetResult()
        $standardError = $standardErrorTask.GetAwaiter().GetResult()
        Assert-Condition (
            [String]::IsNullOrEmpty($standardOutput)
        ) "$Label wrote to standard output on a silent startup path."
        Assert-Condition (
            [String]::IsNullOrEmpty($standardError)
        ) "$Label wrote to standard error on a silent startup path."

        return [pscustomobject]@{
            Mode = $Label
            Host = if ($expectUiHost) { 'WinUI hidden' } else { 'Headless' }
            TopLevelWindows = $maximumTopLevelWindows
            VisibleWindows = $maximumVisibleWindows
            Exit = $exitCode
            Advisory = $false
        }
    }
    finally {
        if ($null -ne $process -and -not $process.HasExited) {
            Stop-TestProcess $process
        }
        if (Test-Path -LiteralPath $settingsPath) {
            Remove-Item -LiteralPath $settingsPath -Force
        }
        if (Test-Path -LiteralPath $plaintextRiskAcknowledgementPath) {
            Remove-Item -LiteralPath $plaintextRiskAcknowledgementPath -Force
        }
    }
}

$sourceRoot = (Resolve-Path -LiteralPath $StagingPath).Path
$sourceExecutable = Join-Path $sourceRoot 'VaultAutoUnlock.exe'
if (-not (Test-Path -LiteralPath $sourceExecutable -PathType Leaf)) {
    throw "The staged executable was not found: $sourceExecutable"
}
foreach ($runtimeData in @(
    'settings.ini',
    'last-status.txt',
    'plaintext-risk-acknowledged'
)) {
    if (Test-Path -LiteralPath (Join-Path $sourceRoot $runtimeData)) {
        throw "Refusing to smoke a staging directory containing $runtimeData."
    }
}

$localAppData = [Environment]::GetFolderPath('LocalApplicationData')
if ([String]::IsNullOrWhiteSpace($localAppData)) {
    throw 'LOCALAPPDATA is required for disposable launch smoke files.'
}
$smokeRoot = Join-Path $localAppData 'VaultAutoUnlockDev\smoke'
$runtimeRoot = Join-Path $smokeRoot (
    'launch-routing-' + [Guid]::NewGuid().ToString('N')
)
Assert-ChildPath $runtimeRoot $smokeRoot
[IO.Directory]::CreateDirectory($runtimeRoot) | Out-Null

$processes = [Collections.Generic.List[Diagnostics.Process]]::new()
$results = [Collections.Generic.List[object]]::new()
try {
    & robocopy.exe `
        $sourceRoot `
        $runtimeRoot `
        /E `
        /COPY:DAT `
        /DCOPY:DAT `
        /R:2 `
        /W:1 `
        /NFL `
        /NDL `
        /NJH `
        /NJS `
        /NP
    if ($LASTEXITCODE -gt 7) {
        throw "Could not create the disposable smoke copy: robocopy $LASTEXITCODE"
    }

    $executable = Join-Path $runtimeRoot 'VaultAutoUnlock.exe'
    Assert-Condition (
        (Get-FileHash -LiteralPath $executable -Algorithm SHA256).Hash -eq
        (Get-FileHash -LiteralPath $sourceExecutable -Algorithm SHA256).Hash
    ) 'The smoke executable differs from the staged executable.'

    $currentBuild = [int](Get-ItemProperty -LiteralPath (
        'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion'
    )).CurrentBuild
    $expectAdvisory = $currentBuild -lt 26200

    [void]$results.Add((Invoke-VisibleMode `
        -Executable $executable `
        -Label 'implicit GUI' `
        -ExpectedDestination $overviewDestination `
        -ExpectedDestinationId 'OverviewNavigationItem' `
        -ExpectedHeadingAutomationId 'OverviewPageHeading' `
        -ExpectAdvisory $expectAdvisory `
        -Processes $processes))
    [void]$results.Add((Invoke-VisibleMode `
        -Executable $executable `
        -Label 'gui' `
        -Arguments 'gui' `
        -ExpectedDestination $overviewDestination `
        -ExpectedDestinationId 'OverviewNavigationItem' `
        -ExpectedHeadingAutomationId 'OverviewPageHeading' `
        -ExpectAdvisory $expectAdvisory `
        -Processes $processes))
    [void]$results.Add((Invoke-VisibleMode `
        -Executable $executable `
        -Label 'setup' `
        -Arguments 'setup' `
        -ExpectedDestination $automaticUnlockDestination `
        -ExpectedDestinationId 'AutomaticUnlockNavigationItem' `
        -ExpectedHeadingAutomationId 'AutomaticUnlockPageHeading' `
        -ExpectAdvisory $expectAdvisory `
        -Processes $processes))

    foreach ($runtimeData in @(
        'settings.ini',
        'last-status.txt',
        'plaintext-risk-acknowledged'
    )) {
        $runtimeDataPath = Join-Path $runtimeRoot $runtimeData
        if (Test-Path -LiteralPath $runtimeDataPath) {
            Remove-Item -LiteralPath $runtimeDataPath -Force
        }
    }

    [void]$results.Add((Invoke-HeadlessMode `
        -Executable $executable `
        -Arguments 'headless-smoke' `
        -ExpectedExitCode 0 `
        -ExpectAdvisory $false `
        -ExpectedStandardOutput 'headless-smoke:ok' `
        -Processes $processes))
    [void]$results.Add((Invoke-HeadlessMode `
        -Executable $executable `
        -Arguments 'dispatcher-smoke' `
        -ExpectedExitCode 0 `
        -ExpectAdvisory $false `
        -ExpectedStandardOutput 'dispatcher-smoke:ok' `
        -HostKind 'WinUI queue' `
        -Processes $processes))
    [void]$results.Add((Invoke-HeadlessMode `
        -Executable $executable `
        -Arguments 'unknown' `
        -ExpectedExitCode 64 `
        -ExpectAdvisory $expectAdvisory `
        -Processes $processes))
    [void]$results.Add((Invoke-HeadlessMode `
        -Executable $executable `
        -Arguments 'probe' `
        -ExpectedExitCode 0 `
        -ExpectAdvisory $expectAdvisory `
        -Processes $processes))
    [void]$results.Add((Invoke-HeadlessMode `
        -Executable $executable `
        -Arguments 'test' `
        -ExpectedExitCode 4 `
        -ExpectAdvisory $expectAdvisory `
        -Processes $processes))
    [void]$results.Add((Invoke-HeadlessMode `
        -Executable $executable `
        -Arguments 'autounlock' `
        -ExpectedExitCode 4 `
        -ExpectAdvisory $expectAdvisory `
        -Processes $processes))
    [void]$results.Add((Invoke-HeadlessMode `
        -Executable $executable `
        -Arguments 'startup' `
        -ExpectedExitCode 4 `
        -ExpectAdvisory $false `
        -RequireSilentStandardError `
        -Processes $processes))

    [void]$results.Add((Invoke-StartupMode `
        -Executable $executable `
        -Label 'startup: neither' `
        -LoginUnlock $false `
        -ResidentStartup $false `
        -ExpectRunning $false `
        -ObservationDelay $ObservationMilliseconds `
        -Processes $processes))
    [void]$results.Add((Invoke-StartupMode `
        -Executable $executable `
        -Label 'startup: Login Unlock only' `
        -LoginUnlock $true `
        -ResidentStartup $false `
        -ExpectRunning $true `
        -ObservationDelay $ObservationMilliseconds `
        -Processes $processes))
    [void]$results.Add((Invoke-StartupMode `
        -Executable $executable `
        -Label 'startup: Resident only' `
        -LoginUnlock $false `
        -ResidentStartup $true `
        -ExpectRunning $true `
        -ObservationDelay $ObservationMilliseconds `
        -Processes $processes))
    [void]$results.Add((Invoke-StartupMode `
        -Executable $executable `
        -Label 'startup: both' `
        -LoginUnlock $true `
        -ResidentStartup $true `
        -ExpectRunning $true `
        -ObservationDelay $ObservationMilliseconds `
        -Processes $processes))

    [void]$results.Add((Invoke-StartupMode `
        -Executable $executable `
        -Label 'tray' `
        -LoginUnlock $false `
        -ResidentStartup $false `
        -ExpectRunning $true `
        -ObservationDelay $ObservationMilliseconds `
        -Arguments 'tray' `
        -Processes $processes))

    $results | Format-Table -AutoSize
    Write-Output 'Windows launch-routing smoke passed.'
}
finally {
    foreach ($process in $processes) {
        Stop-TestProcess $process
        $process.Dispose()
    }
    if (Test-Path -LiteralPath $runtimeRoot) {
        Assert-ChildPath $runtimeRoot $smokeRoot
        Remove-Item -LiteralPath $runtimeRoot -Recurse -Force
    }
}
