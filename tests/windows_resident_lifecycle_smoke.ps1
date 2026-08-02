[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$StagingPath,

    [string]$EvidenceDirectory,

    [switch]$AllowFocusChange,

    [ValidateSet('All', 'ResidentActivation')]
    [string]$Scenario = 'All',

    [ValidateRange(1000, 10000)]
    [int]$InteractionTimeoutMilliseconds = 5000,

    [ValidateRange(2000, 5000)]
    [int]$ShutdownLimitMilliseconds = 2500
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

if ($env:OS -ne 'Windows_NT') {
    throw 'The Resident Mode lifecycle smoke requires Windows.'
}
if (-not $AllowFocusChange) {
    throw (
        'This smoke opens and activates the Management Window and a Resident Surface ' +
        'menu. Re-run with -AllowFocusChange only when foreground changes are acceptable.'
    )
}

function Get-FullPath {
    param([Parameter(Mandatory = $true)] [string]$Path)

    return [IO.Path]::GetFullPath($Path).TrimEnd('\', '/')
}

function Test-SameOrChildPath {
    param(
        [Parameter(Mandatory = $true)] [string]$Path,
        [Parameter(Mandatory = $true)] [string]$Root
    )

    $resolvedPath = Get-FullPath $Path
    $resolvedRoot = Get-FullPath $Root
    if ($resolvedPath.Equals($resolvedRoot, [StringComparison]::OrdinalIgnoreCase)) {
        return $true
    }
    return $resolvedPath.StartsWith(
        $resolvedRoot + [IO.Path]::DirectorySeparatorChar,
        [StringComparison]::OrdinalIgnoreCase
    )
}

function Assert-ChildPath {
    param(
        [Parameter(Mandatory = $true)] [string]$Path,
        [Parameter(Mandatory = $true)] [string]$Root
    )

    if (-not (Test-SameOrChildPath -Path $Path -Root $Root) -or
        (Get-FullPath $Path).Equals(
            (Get-FullPath $Root),
            [StringComparison]::OrdinalIgnoreCase
        )) {
        throw "Disposable path must remain below $(Get-FullPath $Root): $(Get-FullPath $Path)"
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

function Get-TreeManifest {
    param([Parameter(Mandatory = $true)] [string]$Root)

    $resolvedRoot = Get-FullPath $Root
    return @(
        Get-ChildItem -LiteralPath $resolvedRoot -File -Recurse -Force |
            Sort-Object FullName |
            ForEach-Object {
                $relative = $_.FullName.Substring($resolvedRoot.Length + 1).Replace('\', '/')
                '{0}`t{1}`t{2}' -f @(
                    $relative,
                    $_.Length,
                    (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash
                )
            }
    )
}

$nativeSource = @"
using System;
using System.Runtime.InteropServices;
using System.Text;

public static class OpaResidentLifecycleNative
{
    private static readonly IntPtr HwndMessage = new IntPtr(-3);
    private const uint IconId = 1;
    private const uint CallbackMessage = 0x8001;
    private const uint NimModify = 0x00000001;
    private const uint NifInfo = 0x00000010;
    private const uint NiifInfo = 0x00000001;
    private const uint NiifNoSound = 0x00000010;
    private const uint NiifRespectQuietTime = 0x00000080;
    private const uint SmtoAbortIfHung = 0x0002;
    private const uint MouseLeftDown = 0x0002;
    private const uint MouseLeftUp = 0x0004;
    private const uint MnGetHmenu = 0x01E1;
    private const uint MfByPosition = 0x00000400;

    private delegate bool EnumWindowsProc(IntPtr window, IntPtr parameter);

    [StructLayout(LayoutKind.Sequential)]
    public struct Rect
    {
        public int Left;
        public int Top;
        public int Right;
        public int Bottom;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct Point
    {
        public int X;
        public int Y;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct NotifyIconIdentifier
    {
        public uint cbSize;
        public IntPtr hWnd;
        public uint uID;
        public Guid guidItem;
    }

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    private struct NotifyIconData
    {
        public uint cbSize;
        public IntPtr hWnd;
        public uint uID;
        public uint uFlags;
        public uint uCallbackMessage;
        public IntPtr hIcon;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 128)]
        public string szTip;
        public uint dwState;
        public uint dwStateMask;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 256)]
        public string szInfo;
        public uint uTimeoutOrVersion;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 64)]
        public string szInfoTitle;
        public uint dwInfoFlags;
        public Guid guidItem;
        public IntPtr hBalloonIcon;
    }

    [DllImport("user32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    private static extern IntPtr FindWindowExW(
        IntPtr parent,
        IntPtr childAfter,
        string className,
        string windowName);

    [DllImport("user32.dll")]
    private static extern bool EnumWindows(EnumWindowsProc callback, IntPtr parameter);

    [DllImport("user32.dll", SetLastError = true)]
    private static extern uint GetWindowThreadProcessId(IntPtr window, out uint processId);

    [DllImport("user32.dll")]
    private static extern bool IsWindowVisible(IntPtr window);

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern int GetWindowTextW(
        IntPtr window,
        StringBuilder text,
        int maximumCount);

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern int GetClassNameW(
        IntPtr window,
        StringBuilder className,
        int maximumCount);

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern IntPtr SendMessageW(
        IntPtr window,
        uint message,
        IntPtr wParam,
        IntPtr lParam);

    [DllImport("user32.dll")]
    private static extern int GetMenuItemCount(IntPtr menu);

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern int GetMenuStringW(
        IntPtr menu,
        uint item,
        StringBuilder text,
        int maximumCount,
        uint flags);

    [DllImport("user32.dll")]
    private static extern uint GetMenuItemID(IntPtr menu, int position);

    [DllImport("user32.dll")]
    private static extern bool GetMenuItemRect(
        IntPtr window,
        IntPtr menu,
        uint item,
        out Rect rectangle);

    [DllImport("user32.dll", SetLastError = true)]
    private static extern IntPtr SendMessageTimeoutW(
        IntPtr window,
        uint message,
        IntPtr wParam,
        IntPtr lParam,
        uint flags,
        uint timeout,
        out UIntPtr result);

    [DllImport("user32.dll", SetLastError = true)]
    private static extern bool PostMessageW(
        IntPtr window,
        uint message,
        IntPtr wParam,
        IntPtr lParam);

    [DllImport("user32.dll", SetLastError = true)]
    private static extern bool SetCursorPos(int x, int y);

    [DllImport("user32.dll")]
    private static extern bool GetCursorPos(out Point point);

    [DllImport("user32.dll")]
    private static extern void mouse_event(
        uint flags,
        uint dx,
        uint dy,
        uint data,
        UIntPtr extraInfo);

    [DllImport("shell32.dll")]
    private static extern int Shell_NotifyIconGetRect(
        ref NotifyIconIdentifier identifier,
        out Rect iconLocation);

    [DllImport("shell32.dll", CharSet = CharSet.Unicode, EntryPoint = "Shell_NotifyIconW")]
    private static extern bool ShellNotifyIcon(uint message, ref NotifyIconData data);

    public static IntPtr FindResidentMessageWindow(uint processId)
    {
        IntPtr child = IntPtr.Zero;
        while (true)
        {
            child = FindWindowExW(
                HwndMessage,
                child,
                "VaultAutoUnlock.ResidentSurface.v1",
                null);
            if (child == IntPtr.Zero)
            {
                return IntPtr.Zero;
            }
            uint ownerProcessId;
            GetWindowThreadProcessId(child, out ownerProcessId);
            if (ownerProcessId == processId)
            {
                return child;
            }
        }
    }

    public static IntPtr FindVisibleWindow(uint processId, string expectedTitle)
    {
        IntPtr match = IntPtr.Zero;
        EnumWindows((window, parameter) =>
        {
            uint ownerProcessId;
            GetWindowThreadProcessId(window, out ownerProcessId);
            if (ownerProcessId != processId || !IsWindowVisible(window))
            {
                return true;
            }
            StringBuilder title = new StringBuilder(256);
            GetWindowTextW(window, title, title.Capacity);
            if (String.Equals(title.ToString(), expectedTitle, StringComparison.Ordinal))
            {
                match = window;
                return false;
            }
            return true;
        }, IntPtr.Zero);
        return match;
    }

    public static int[] FindVisibleMenuItem(
        uint processId,
        string expectedText,
        uint expectedCommandId)
    {
        int[] match = null;
        EnumWindows((window, parameter) =>
        {
            if (!IsWindowVisible(window))
            {
                return true;
            }
            uint ownerProcessId;
            GetWindowThreadProcessId(window, out ownerProcessId);
            if (ownerProcessId != processId)
            {
                return true;
            }
            StringBuilder className = new StringBuilder(64);
            GetClassNameW(window, className, className.Capacity);
            if (!String.Equals(className.ToString(), "#32768", StringComparison.Ordinal))
            {
                return true;
            }
            IntPtr menu = SendMessageW(
                window,
                MnGetHmenu,
                IntPtr.Zero,
                IntPtr.Zero);
            int itemCount = GetMenuItemCount(menu);
            for (int position = 0; position < itemCount; ++position)
            {
                StringBuilder text = new StringBuilder(256);
                GetMenuStringW(
                    menu,
                    (uint)position,
                    text,
                    text.Capacity,
                    MfByPosition);
                if (!String.Equals(text.ToString(), expectedText, StringComparison.Ordinal) ||
                    GetMenuItemID(menu, position) != expectedCommandId)
                {
                    continue;
                }
                Rect rectangle;
                if (GetMenuItemRect(window, menu, (uint)position, out rectangle))
                {
                    match = new int[] {
                        rectangle.Left,
                        rectangle.Top,
                        rectangle.Right,
                        rectangle.Bottom
                    };
                    return false;
                }
            }
            return true;
        }, IntPtr.Zero);
        return match;
    }

    public static int[] GetNotificationIconRect(IntPtr callbackWindow)
    {
        if (callbackWindow == IntPtr.Zero)
        {
            return null;
        }
        NotifyIconIdentifier identifier = new NotifyIconIdentifier();
        identifier.cbSize = (uint)Marshal.SizeOf(typeof(NotifyIconIdentifier));
        identifier.hWnd = callbackWindow;
        identifier.uID = IconId;
        Rect rectangle;
        if (Shell_NotifyIconGetRect(ref identifier, out rectangle) < 0)
        {
            return null;
        }
        return new int[] { rectangle.Left, rectangle.Top, rectangle.Right, rectangle.Bottom };
    }

    public static bool ShowTestNotification(
        IntPtr callbackWindow,
        string title,
        string message)
    {
        NotifyIconData data = new NotifyIconData();
        data.cbSize = (uint)Marshal.SizeOf(typeof(NotifyIconData));
        data.hWnd = callbackWindow;
        data.uID = IconId;
        data.uFlags = NifInfo;
        data.szTip = String.Empty;
        data.szInfo = message;
        data.szInfoTitle = title;
        data.dwInfoFlags = NiifInfo | NiifNoSound | NiifRespectQuietTime;
        return ShellNotifyIcon(NimModify, ref data);
    }

    public static bool SendVersion4Callback(
        IntPtr callbackWindow,
        uint eventCode,
        int[] rectangle,
        uint timeoutMilliseconds)
    {
        IntPtr wParam = PackPoint(rectangle);
        IntPtr lParam = new IntPtr(unchecked((int)((IconId << 16) | (eventCode & 0xffff))));
        UIntPtr result;
        return SendMessageTimeoutW(
            callbackWindow,
            CallbackMessage,
            wParam,
            lParam,
            SmtoAbortIfHung,
            timeoutMilliseconds,
            out result) != IntPtr.Zero;
    }

    public static bool PostVersion4Callback(
        IntPtr callbackWindow,
        uint eventCode,
        int[] rectangle)
    {
        IntPtr wParam = PackPoint(rectangle);
        IntPtr lParam = new IntPtr(unchecked((int)((IconId << 16) | (eventCode & 0xffff))));
        return PostMessageW(callbackWindow, CallbackMessage, wParam, lParam);
    }

    public static int[] GetCursorPosition()
    {
        Point point;
        return GetCursorPos(out point) ? new int[] { point.X, point.Y } : null;
    }

    public static bool ClickPoint(int x, int y)
    {
        if (!SetCursorPos(x, y))
        {
            return false;
        }
        mouse_event(MouseLeftDown, 0, 0, 0, UIntPtr.Zero);
        mouse_event(MouseLeftUp, 0, 0, 0, UIntPtr.Zero);
        return true;
    }

    public static bool RestoreCursor(int[] point)
    {
        return point != null && point.Length == 2 && SetCursorPos(point[0], point[1]);
    }

    private static IntPtr PackPoint(int[] rectangle)
    {
        int x = rectangle[0] + ((rectangle[2] - rectangle[0]) / 2);
        int y = rectangle[1] + ((rectangle[3] - rectangle[1]) / 2);
        uint packed = ((uint)(ushort)y << 16) | (ushort)x;
        return new IntPtr(unchecked((int)packed));
    }
}
"@

Add-Type -TypeDefinition $nativeSource
Add-Type -AssemblyName UIAutomationClient
Add-Type -AssemblyName UIAutomationTypes

$windowTitle = 'Vault Auto Unlock'
$directQuitText = ([char[]]@(0x9000, 0x51FA, 0x7A0B, 0x5E8F)) -join ''
$ninSelect = 0x0400
$ninBalloonUserClick = 0x0405
$wmContextMenu = 0x007B
$productionShutdownDeadlineMilliseconds = 2000

function New-AppProcess {
    param(
        [Parameter(Mandatory = $true)] [string]$Executable,
        [string]$Arguments = ''
    )

    $start = [Diagnostics.ProcessStartInfo]::new()
    $start.FileName = $Executable
    $start.Arguments = $Arguments
    $start.WorkingDirectory = Split-Path -Parent $Executable
    $start.UseShellExecute = $false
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

function Wait-VisibleManagementWindow {
    param(
        [Parameter(Mandatory = $true)] [Diagnostics.Process]$Process,
        [int]$TimeoutMilliseconds = $InteractionTimeoutMilliseconds,
        [switch]$ReturnNullOnTimeout
    )

    $deadline = [DateTime]::UtcNow.AddMilliseconds($TimeoutMilliseconds)
    do {
        $Process.Refresh()
        if ($Process.HasExited) {
            throw "Process $($Process.Id) exited before its Management Window appeared."
        }
        $window = [OpaResidentLifecycleNative]::FindVisibleWindow(
            [uint32]$Process.Id,
            $windowTitle
        )
        if ($window -ne [IntPtr]::Zero) {
            return $window
        }
        Start-Sleep -Milliseconds 50
    } while ([DateTime]::UtcNow -lt $deadline)

    if ($ReturnNullOnTimeout) {
        return [IntPtr]::Zero
    }
    throw "Process $($Process.Id) did not expose the Management Window."
}

function Wait-NoVisibleManagementWindow {
    param(
        [Parameter(Mandatory = $true)] [Diagnostics.Process]$Process,
        [int]$TimeoutMilliseconds = $InteractionTimeoutMilliseconds
    )

    $deadline = [DateTime]::UtcNow.AddMilliseconds($TimeoutMilliseconds)
    do {
        $Process.Refresh()
        if ($Process.HasExited) {
            throw "Process $($Process.Id) exited instead of entering Resident Mode."
        }
        $window = [OpaResidentLifecycleNative]::FindVisibleWindow(
            [uint32]$Process.Id,
            $windowTitle
        )
        if ($window -eq [IntPtr]::Zero) {
            return
        }
        Start-Sleep -Milliseconds 50
    } while ([DateTime]::UtcNow -lt $deadline)

    throw "Process $($Process.Id) kept a visible Management Window."
}

function Wait-ResidentIcon {
    param(
        [Parameter(Mandatory = $true)] [Diagnostics.Process]$Process,
        [Parameter(Mandatory = $true)] [bool]$Present,
        [int]$TimeoutMilliseconds = $InteractionTimeoutMilliseconds
    )

    $deadline = [DateTime]::UtcNow.AddMilliseconds($TimeoutMilliseconds)
    do {
        $Process.Refresh()
        $callbackWindow = [OpaResidentLifecycleNative]::FindResidentMessageWindow(
            [uint32]$Process.Id
        )
        $rectangle = if ($callbackWindow -ne [IntPtr]::Zero) {
            [OpaResidentLifecycleNative]::GetNotificationIconRect($callbackWindow)
        }
        else {
            $null
        }
        $found = $callbackWindow -ne [IntPtr]::Zero -and $null -ne $rectangle
        if ($found -eq $Present) {
            if ($Present) {
                return [pscustomobject]@{
                    CallbackWindow = $callbackWindow
                    Rectangle = [int[]]$rectangle
                }
            }
            return $null
        }
        Start-Sleep -Milliseconds 50
    } while ([DateTime]::UtcNow -lt $deadline)

    $expectation = if ($Present) { 'appear' } else { 'be removed' }
    throw "The Resident Surface icon did not $expectation for process $($Process.Id)."
}

function Close-ToResident {
    param(
        [Parameter(Mandatory = $true)] [Diagnostics.Process]$Process,
        [Parameter(Mandatory = $true)] [string]$Label
    )

    $Process.Refresh()
    Assert-Condition (
        $Process.CloseMainWindow()
    ) "$Label rejected a normal Management Window close."
    Wait-NoVisibleManagementWindow -Process $Process
    $icon = Wait-ResidentIcon -Process $Process -Present $true
    return $icon
}

function Invoke-Version4Activation {
    param(
        [Parameter(Mandatory = $true)] [Diagnostics.Process]$Process,
        [Parameter(Mandatory = $true)] [uint32]$EventCode,
        [Parameter(Mandatory = $true)] [string]$Label
    )

    $icon = Wait-ResidentIcon -Process $Process -Present $true
    Assert-Condition (
        [OpaResidentLifecycleNative]::SendVersion4Callback(
            $icon.CallbackWindow,
            $EventCode,
            $icon.Rectangle,
            [uint32]$InteractionTimeoutMilliseconds
        )
    ) "$Label callback was rejected or timed out."
    $window = Wait-VisibleManagementWindow -Process $Process
    [void](Wait-ResidentIcon -Process $Process -Present $false)
    return $window
}

function Find-VisibleAutomationElement {
    param(
        [Parameter(Mandatory = $true)] [string]$Name,
        [Nullable[int]]$ProcessId,
        [Windows.Automation.ControlType]$ControlType,
        [int]$TimeoutMilliseconds = $InteractionTimeoutMilliseconds
    )

    $deadline = [DateTime]::UtcNow.AddMilliseconds($TimeoutMilliseconds)
    do {
        try {
            $condition = [Windows.Automation.PropertyCondition]::new(
                [Windows.Automation.AutomationElement]::NameProperty,
                $Name
            )
            $matches = [Windows.Automation.AutomationElement]::RootElement.FindAll(
                [Windows.Automation.TreeScope]::Descendants,
                $condition
            )
            foreach ($element in $matches) {
                try {
                    $current = $element.Current
                    if (-not $current.IsOffscreen -and
                        ($null -eq $ProcessId -or
                            $current.ProcessId -eq [int]$ProcessId) -and
                        ($null -eq $ControlType -or
                            $current.ControlType -eq $ControlType)) {
                        $bounds = $current.BoundingRectangle
                        if (-not $bounds.IsEmpty -and $bounds.Width -gt 0 -and
                            $bounds.Height -gt 0) {
                            return $element
                        }
                    }
                }
                catch {
                    # Shell-owned transient elements can disappear while sampled.
                }
            }
        }
        catch {
            # The desktop automation tree can change while a popup animates.
        }
        Start-Sleep -Milliseconds 50
    } while ([DateTime]::UtcNow -lt $deadline)

    return $null
}

function Wait-VisibleNativeMenuItem {
    param(
        [Parameter(Mandatory = $true)] [Diagnostics.Process]$Process,
        [Parameter(Mandatory = $true)] [string]$Name,
        [Parameter(Mandatory = $true)] [uint32]$CommandId,
        [int]$TimeoutMilliseconds = $InteractionTimeoutMilliseconds
    )

    $deadline = [DateTime]::UtcNow.AddMilliseconds($TimeoutMilliseconds)
    do {
        $Process.Refresh()
        if ($Process.HasExited) {
            throw "The process exited before the native menu item appeared."
        }
        $bounds = [OpaResidentLifecycleNative]::FindVisibleMenuItem(
            [uint32]$Process.Id,
            $Name,
            $CommandId
        )
        if ($null -ne $bounds) {
            return $bounds
        }
        Start-Sleep -Milliseconds 50
    } while ([DateTime]::UtcNow -lt $deadline)

    return $null
}

function Click-AutomationElement {
    param([Parameter(Mandatory = $true)] $Element)

    $bounds = $Element.Current.BoundingRectangle
    $x = [int][Math]::Round($bounds.Left + ($bounds.Width / 2.0))
    $y = [int][Math]::Round($bounds.Top + ($bounds.Height / 2.0))
    $cursor = [OpaResidentLifecycleNative]::GetCursorPosition()
    try {
        Assert-Condition (
            [OpaResidentLifecycleNative]::ClickPoint($x, $y)
        ) "Could not click the automation element at $x,$y."
    }
    finally {
        if ($null -ne $cursor) {
            Start-Sleep -Milliseconds 50
            [void][OpaResidentLifecycleNative]::RestoreCursor($cursor)
        }
    }
}

function Find-WindowAutomationElementById {
    param(
        [Parameter(Mandatory = $true)] [IntPtr]$Window,
        [Parameter(Mandatory = $true)] [string]$AutomationId,
        [int]$TimeoutMilliseconds = $InteractionTimeoutMilliseconds
    )

    $deadline = [DateTime]::UtcNow.AddMilliseconds($TimeoutMilliseconds)
    do {
        try {
            $root = [Windows.Automation.AutomationElement]::FromHandle($Window)
            $condition = [Windows.Automation.PropertyCondition]::new(
                [Windows.Automation.AutomationElement]::AutomationIdProperty,
                $AutomationId
            )
            $element = $root.FindFirst(
                [Windows.Automation.TreeScope]::Descendants,
                $condition
            )
            if ($null -ne $element -and -not $element.Current.IsOffscreen) {
                return $element
            }
        }
        catch {
            # The XAML tree can change while the Management Window is activating.
        }
        Start-Sleep -Milliseconds 50
    } while ([DateTime]::UtcNow -lt $deadline)

    throw "The Management Window did not expose $AutomationId."
}

function Select-DiagnosticsDestination {
    param([Parameter(Mandatory = $true)] [IntPtr]$Window)

    $item = Find-WindowAutomationElementById `
        -Window $Window `
        -AutomationId 'DiagnosticsNavigationItem'
    $patternObject = $item.GetCurrentPattern(
        [Windows.Automation.SelectionItemPattern]::Pattern
    )
    ([Windows.Automation.SelectionItemPattern]$patternObject).Select()
    [void](Find-WindowAutomationElementById `
        -Window $Window `
        -AutomationId 'DiagnosticsPageHeading')
}

function Assert-DiagnosticsDestination {
    param([Parameter(Mandatory = $true)] [IntPtr]$Window)

    $item = Find-WindowAutomationElementById `
        -Window $Window `
        -AutomationId 'DiagnosticsNavigationItem'
    $patternObject = $item.GetCurrentPattern(
        [Windows.Automation.SelectionItemPattern]::Pattern
    )
    $pattern = [Windows.Automation.SelectionItemPattern]$patternObject
    Assert-Condition (
        $pattern.Current.IsSelected
    ) 'Resident reopen did not retain the Diagnostics destination.'
    [void](Find-WindowAutomationElementById `
        -Window $Window `
        -AutomationId 'DiagnosticsPageHeading')
}

function Write-ResidentFixture {
    param([Parameter(Mandatory = $true)] [string]$Path)

    $content = @"
[Credential]
Password=

[Startup]
LoginUnlock=false
ResidentStartup=true
DelaySeconds=180
TimeoutSeconds=10

[Window]
ClosePreference=resident
SidebarForm=expanded
"@
    [IO.File]::WriteAllText(
        $Path,
        $content,
        [Text.UTF8Encoding]::new($false)
    )
    $content = $null
}

function Write-Evidence {
    param(
        [Parameter(Mandatory = $true)] [string]$Directory,
        [Parameter(Mandatory = $true)] [object[]]$Results,
        [Parameter(Mandatory = $true)] [string]$SourceRoot,
        [Parameter(Mandatory = $true)] [string]$ExecutableHash,
        [Parameter(Mandatory = $true)] [string]$PayloadManifestHash,
        [Parameter(Mandatory = $true)] [int]$PayloadFiles,
        [Parameter(Mandatory = $true)] [long]$PayloadBytes,
        [Parameter(Mandatory = $true)] $WindowsVersion,
        [Parameter(Mandatory = $true)] [string]$Status,
        [string]$Failure = ''
    )

    [IO.Directory]::CreateDirectory($Directory) | Out-Null
    $encoding = [Text.UTF8Encoding]::new($false)
    [string[]]$tsv = @($Results | ConvertTo-Csv -NoTypeInformation -Delimiter "`t")
    [IO.File]::WriteAllLines(
        (Join-Path $Directory 'windows-resident-lifecycle-smoke.tsv'),
        $tsv,
        $encoding
    )
    $summary = @(
        "Status: $Status"
        "Scenario: $Scenario"
        "TimestampUtc: $([DateTime]::UtcNow.ToString('o'))"
        "DisplayVersion: $($WindowsVersion.DisplayVersion)"
        "CurrentBuild: $($WindowsVersion.CurrentBuild)"
        "UBR: $($WindowsVersion.UBR)"
        "SourceStaging: $SourceRoot"
        "SourceExecutableSha256: $ExecutableHash"
        "PayloadManifestSha256: $PayloadManifestHash"
        "PayloadFilesIncludingManifest: $PayloadFiles"
        "PayloadBytesIncludingManifest: $PayloadBytes"
        "CasesCompleted: $($Results.Count)"
        "ProductionShutdownDeadlineMilliseconds: $productionShutdownDeadlineMilliseconds"
        "ShutdownLimitMilliseconds: $ShutdownLimitMilliseconds"
        'RuntimeIsolation: complete disposable staging under LOCALAPPDATA'
        'RepositoryRuntimeData: not read or modified'
        'NotificationSource: smoke harness Shell_NotifyIcon NIM_MODIFY against the production icon'
        ('NotificationScope: activation callback only; product result generation ' +
            'and sanitization not claimed')
        'ShutdownScope: idle Direct Quit only; not the full ADR-0035 timing matrix'
        'ExplorerRestart: NOT_RUN'
        'OsShutdown: NOT_RUN'
    )
    if (-not [String]::IsNullOrWhiteSpace($Failure)) {
        $summary += "Failure: $Failure"
    }
    [IO.File]::WriteAllLines(
        (Join-Path $Directory 'windows-resident-lifecycle-smoke.txt'),
        $summary,
        $encoding
    )
}

$localAppData = [Environment]::GetFolderPath('LocalApplicationData')
Assert-Condition (
    -not [String]::IsNullOrWhiteSpace($localAppData)
) 'LOCALAPPDATA is required for the Resident Mode lifecycle smoke.'
$localAppData = Get-FullPath $localAppData

$sourceRoot = (Resolve-Path -LiteralPath $StagingPath).Path
Assert-Condition (
    Test-SameOrChildPath -Path $sourceRoot -Root $localAppData
) 'StagingPath must be inside LOCALAPPDATA; repository-adjacent payloads are refused.'
$sourceExecutable = Join-Path $sourceRoot 'VaultAutoUnlock.exe'
$sourceManifestPath = Join-Path $sourceRoot 'payload-manifest.json'
Assert-Condition (
    Test-Path -LiteralPath $sourceExecutable -PathType Leaf
) "The staged executable was not found: $sourceExecutable"
Assert-Condition (
    Test-Path -LiteralPath $sourceManifestPath -PathType Leaf
) "The complete staging manifest was not found: $sourceManifestPath"

$sourceRuntimeData = @(
    Get-ChildItem -LiteralPath $sourceRoot -File -Recurse -Force |
        Where-Object {
            $_.Name -ieq 'settings.ini' -or $_.Name -ieq 'last-status.txt'
        }
)
Assert-Condition (
    $sourceRuntimeData.Count -eq 0
) 'The source staging tree contains settings.ini or last-status.txt and cannot be used.'
$sourceFiles = @(Get-ChildItem -LiteralPath $sourceRoot -File -Recurse -Force)
$sourceExecutableHash = (
    Get-FileHash -LiteralPath $sourceExecutable -Algorithm SHA256
).Hash
$sourcePayloadManifestHash = (
    Get-FileHash -LiteralPath $sourceManifestPath -Algorithm SHA256
).Hash
$sourcePayloadBytes = [long](
    $sourceFiles | Measure-Object -Property Length -Sum
).Sum

$windowsVersion = Get-ItemProperty -LiteralPath (
    'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion'
)
Assert-Condition (
    [string]$windowsVersion.DisplayVersion -ceq '25H2' -and
    [int]$windowsVersion.CurrentBuild -ge 26200
) (
    'This acceptance smoke is limited to Windows 11 25H2 build 26200 or later; ' +
    "current host is $($windowsVersion.DisplayVersion) build $($windowsVersion.CurrentBuild)."
)

$existingProcesses = @(Get-Process -Name 'VaultAutoUnlock' -ErrorAction SilentlyContinue)
Assert-Condition (
    $existingProcesses.Count -eq 0
) 'Close every existing VaultAutoUnlock process before running this smoke.'

$smokeRoot = Join-Path $localAppData 'VaultAutoUnlockDev\smoke'
$runtimeRoot = Join-Path $smokeRoot (
    'resident-lifecycle-' + [Guid]::NewGuid().ToString('N')
)
Assert-ChildPath -Path $runtimeRoot -Root $smokeRoot
Assert-Condition (
    -not (Test-SameOrChildPath -Path $runtimeRoot -Root $sourceRoot)
) 'The disposable runtime path must not be inside the source staging tree.'
Assert-Condition (
    -not (Test-SameOrChildPath -Path $sourceRoot -Root $runtimeRoot)
) 'The source staging tree must not be inside the disposable runtime path.'

$resolvedEvidenceDirectory = ''
if (-not [String]::IsNullOrWhiteSpace($EvidenceDirectory)) {
    $resolvedEvidenceDirectory = Get-FullPath $EvidenceDirectory
    Assert-Condition (
        -not (Test-SameOrChildPath -Path $resolvedEvidenceDirectory -Root $sourceRoot)
    ) 'EvidenceDirectory must not be inside the source staging tree.'
    Assert-Condition (
        -not (Test-SameOrChildPath -Path $resolvedEvidenceDirectory -Root $runtimeRoot)
    ) 'EvidenceDirectory must not be inside the disposable runtime tree.'
}

[IO.Directory]::CreateDirectory($smokeRoot) | Out-Null
[IO.Directory]::CreateDirectory($runtimeRoot) | Out-Null
$processes = [Collections.Generic.List[Diagnostics.Process]]::new()
$results = [Collections.Generic.List[object]]::new()
$failureMessages = [Collections.Generic.List[string]]::new()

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
        /NP | Out-Null
    $copyExitCode = $LASTEXITCODE
    if ($copyExitCode -gt 7) {
        throw "Could not create the disposable staging copy: robocopy $copyExitCode"
    }

    $sourceTreeManifest = @(Get-TreeManifest $sourceRoot)
    $runtimeTreeManifest = @(Get-TreeManifest $runtimeRoot)
    $manifestDifference = @(
        Compare-Object `
            -ReferenceObject $sourceTreeManifest `
            -DifferenceObject $runtimeTreeManifest
    )
    Assert-Condition (
        $manifestDifference.Count -eq 0
    ) 'The disposable runtime tree differs from the complete source staging tree.'

    $executable = Join-Path $runtimeRoot 'VaultAutoUnlock.exe'
    $settingsPath = Join-Path $runtimeRoot 'settings.ini'
    Write-ResidentFixture -Path $settingsPath

    $primary = New-AppProcess -Executable $executable -Arguments 'startup'
    [void]$processes.Add($primary)
    Wait-NoVisibleManagementWindow -Process $primary -TimeoutMilliseconds 12000
    [void](Wait-ResidentIcon -Process $primary -Present $true -TimeoutMilliseconds 12000)
    Wait-NoVisibleManagementWindow -Process $primary
    [void]$results.Add([pscustomobject]@{
        Case = 'Resident Startup'
        ProcessId = $primary.Id
        Result = 'hidden host and resident icon present'
        Detail = 'startup with ResidentStartup=true and LoginUnlock=false'
    })

    if ($Scenario -eq 'All') {
        $reopenedWindow = Invoke-Version4Activation `
            -Process $primary `
            -EventCode $ninSelect `
            -Label 'notification-area reopen'
        Assert-Condition (
            $reopenedWindow -ne [IntPtr]::Zero -and -not $primary.HasExited
        ) 'Resident Surface reopen did not reuse the original process.'
        [void]$results.Add([pscustomobject]@{
            Case = 'Resident Surface reopen'
            ProcessId = $primary.Id
            Result = 'same process window visible'
            Detail = 'NIN_SELECT callback; icon removed while Management Window is visible'
        })

        Select-DiagnosticsDestination -Window $reopenedWindow
        [void](Close-ToResident -Process $primary -Label 'Resident Close')
        [void]$results.Add([pscustomobject]@{
            Case = 'Resident Close'
            ProcessId = $primary.Id
            Result = 'process stayed resident'
            Detail = 'Diagnostics destination selected before normal close'
        })
    }

    $secondary = New-AppProcess -Executable $executable -Arguments 'gui'
    [void]$processes.Add($secondary)
    Assert-Condition (
        $secondary.WaitForExit($InteractionTimeoutMilliseconds)
    ) (
        'The secondary AppInstance did not finish activation redirection within ' +
        "${InteractionTimeoutMilliseconds}ms."
    )
    Assert-Condition (
        $secondary.ExitCode -eq 0
    ) "The secondary AppInstance exited with code $($secondary.ExitCode)."
    $liveInstances = @(
        Get-Process -Name 'VaultAutoUnlock' -ErrorAction SilentlyContinue
    )
    Assert-Condition (
        $liveInstances.Count -eq 1 -and $liveInstances[0].Id -eq $primary.Id
    ) 'AppInstance redirection left more than one long-lived UI process.'
    $redirectedWindow = Wait-VisibleManagementWindow -Process $primary
    [void](Wait-ResidentIcon -Process $primary -Present $false)
    Assert-Condition (
        $redirectedWindow -ne [IntPtr]::Zero -and -not $primary.HasExited
    ) 'AppInstance activation did not reopen the original UI process.'
    $secondaryDetail = if ($Scenario -eq 'All') {
        Assert-DiagnosticsDestination -Window $redirectedWindow
        "secondary pid $($secondary.Id) exited 0; original window visible; " +
            'Diagnostics destination retained'
    }
    else {
        "secondary pid $($secondary.Id) exited 0; cold Resident host window visible"
    }
    [void]$results.Add([pscustomobject]@{
        Case = 'Second AppInstance activation'
        ProcessId = $primary.Id
        Result = 'redirected'
        Detail = $secondaryDetail
    })

    if ($Scenario -eq 'All') {
    $notificationIcon = Close-ToResident `
        -Process $primary `
        -Label 'pre-notification Resident Close'
    $notificationToken = [Guid]::NewGuid().ToString('N').Substring(0, 8)
    $notificationTitle = "OPA Resident smoke $notificationToken"
    Assert-Condition (
        [OpaResidentLifecycleNative]::ShowTestNotification(
            $notificationIcon.CallbackWindow,
            $notificationTitle,
            'Notification activation verification; no credential data.'
        )
    ) 'Shell_NotifyIcon rejected the safe, silent smoke notification.'

    $notificationActivation = 'NIN_BALLOONUSERCLICK callback'
    $notificationWindow = [IntPtr]::Zero
    $notificationElement = Find-VisibleAutomationElement `
        -Name $notificationTitle `
        -TimeoutMilliseconds 2500
    if ($null -ne $notificationElement) {
        Click-AutomationElement -Element $notificationElement
        $notificationActivation = 'visible notification pointer click'
        $notificationWindow = Wait-VisibleManagementWindow `
            -Process $primary `
            -TimeoutMilliseconds 2500 `
            -ReturnNullOnTimeout
    }
    if ($notificationWindow -eq [IntPtr]::Zero) {
        if ($notificationActivation -eq 'visible notification pointer click') {
            $notificationActivation =
                'visible notification pointer click with NIN_BALLOONUSERCLICK fallback'
        }
        Assert-Condition (
            [OpaResidentLifecycleNative]::SendVersion4Callback(
                $notificationIcon.CallbackWindow,
                [uint32]$ninBalloonUserClick,
                $notificationIcon.Rectangle,
                [uint32]$InteractionTimeoutMilliseconds
            )
        ) 'NIN_BALLOONUSERCLICK callback was rejected or timed out.'
        $notificationWindow = Wait-VisibleManagementWindow -Process $primary
    }
    [void](Wait-ResidentIcon -Process $primary -Present $false)
    Assert-Condition (
        $notificationWindow -ne [IntPtr]::Zero -and -not $primary.HasExited
    ) 'Notification activation did not reopen the original UI process.'
    [void]$results.Add([pscustomobject]@{
        Case = 'Notification activation'
        ProcessId = $primary.Id
        Result = 'same process window visible'
        Detail = $notificationActivation
    })

    $quitIcon = Close-ToResident -Process $primary -Label 'pre-Direct Quit Resident Close'
    Assert-Condition (
        [OpaResidentLifecycleNative]::PostVersion4Callback(
            $quitIcon.CallbackWindow,
            [uint32]$wmContextMenu,
            $quitIcon.Rectangle
        )
    ) 'The Resident Surface context-menu callback could not be queued.'
    $quitItemBounds = Wait-VisibleNativeMenuItem `
        -Process $primary `
        -Name $directQuitText `
        -CommandId 3
    Assert-Condition (
        $null -ne $quitItemBounds
    ) 'The Resident Surface popup did not expose its Direct Quit menu item.'

    $shutdownWatch = [Diagnostics.Stopwatch]::StartNew()
    $quitX = [int](($quitItemBounds[0] + $quitItemBounds[2]) / 2)
    $quitY = [int](($quitItemBounds[1] + $quitItemBounds[3]) / 2)
    $cursor = [OpaResidentLifecycleNative]::GetCursorPosition()
    try {
        Assert-Condition (
            [OpaResidentLifecycleNative]::ClickPoint($quitX, $quitY)
        ) 'Could not click the Direct Quit menu item.'
    }
    finally {
        if ($null -ne $cursor) {
            Start-Sleep -Milliseconds 50
            [void][OpaResidentLifecycleNative]::RestoreCursor($cursor)
        }
    }
    $exitedWithinBound = $primary.WaitForExit($ShutdownLimitMilliseconds)
    $shutdownWatch.Stop()
    Assert-Condition (
        $exitedWithinBound
    ) "Direct Quit exceeded the ${ShutdownLimitMilliseconds}ms observation bound."
    Assert-Condition (
        $shutdownWatch.ElapsedMilliseconds -le $ShutdownLimitMilliseconds
    ) "Direct Quit was observed after $($shutdownWatch.ElapsedMilliseconds)ms."
    Assert-Condition (
        $primary.ExitCode -eq 0
    ) "Direct Quit returned exit code $($primary.ExitCode)."
    Assert-Condition (
        @(Get-Process -Name 'VaultAutoUnlock' -ErrorAction SilentlyContinue).Count -eq 0
    ) 'A VaultAutoUnlock process remained after Direct Quit.'

    $iconDeadline = [DateTime]::UtcNow.AddMilliseconds($InteractionTimeoutMilliseconds)
    do {
        $remainingIcon = [OpaResidentLifecycleNative]::GetNotificationIconRect(
            $quitIcon.CallbackWindow
        )
        if ($null -eq $remainingIcon) {
            break
        }
        Start-Sleep -Milliseconds 50
    } while ([DateTime]::UtcNow -lt $iconDeadline)
    Assert-Condition (
        $null -eq $remainingIcon
    ) 'The Resident Surface icon remained registered after Direct Quit.'
    [void]$results.Add([pscustomobject]@{
        Case = 'Direct Quit and bounded shutdown'
        ProcessId = $primary.Id
        Result = 'process and icon removed'
        Detail = (
            "$($shutdownWatch.ElapsedMilliseconds)ms observed; " +
            "${productionShutdownDeadlineMilliseconds}ms production deadline plus " +
            "$($ShutdownLimitMilliseconds -
                $productionShutdownDeadlineMilliseconds)ms harness margin"
        )
    })
    }
}
catch {
    [void]$failureMessages.Add("Execution: $($_.Exception.Message)")
}

foreach ($process in $processes) {
    try {
        Stop-TestProcess $process
        $process.Refresh()
        if (-not $process.HasExited) {
            throw "Process $($process.Id) is still running."
        }
    }
    catch {
        [void]$failureMessages.Add("Process cleanup: $($_.Exception.Message)")
    }
    finally {
        try {
            $process.Dispose()
        }
        catch {
            [void]$failureMessages.Add("Process disposal: $($_.Exception.Message)")
        }
    }
}

try {
    Assert-ChildPath -Path $runtimeRoot -Root $smokeRoot
    if (Test-Path -LiteralPath $runtimeRoot) {
        Remove-Item -LiteralPath $runtimeRoot -Recurse -Force
    }
    if (Test-Path -LiteralPath $runtimeRoot) {
        throw "Disposable runtime tree still exists: $runtimeRoot"
    }
}
catch {
    [void]$failureMessages.Add("Filesystem cleanup: $($_.Exception.Message)")
}

if (-not [String]::IsNullOrWhiteSpace($resolvedEvidenceDirectory)) {
    $status = if ($failureMessages.Count -eq 0) { 'PASS' } else { 'FAIL' }
    try {
        Write-Evidence `
            -Directory $resolvedEvidenceDirectory `
            -Results @($results) `
            -SourceRoot $sourceRoot `
            -ExecutableHash $sourceExecutableHash `
            -PayloadManifestHash $sourcePayloadManifestHash `
            -PayloadFiles $sourceFiles.Count `
            -PayloadBytes $sourcePayloadBytes `
            -WindowsVersion $windowsVersion `
            -Status $status `
            -Failure (@($failureMessages) -join ' | ')
    }
    catch {
        [void]$failureMessages.Add("Evidence write: $($_.Exception.Message)")
    }
}

if ($failureMessages.Count -ne 0) {
    throw (@($failureMessages) -join ' | ')
}

$results | Format-Table -AutoSize
Write-Output 'Windows Resident Mode lifecycle smoke passed.'
