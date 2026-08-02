[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$StagingPath,

    [string]$EvidenceDirectory,

    [ValidateSet('All', 'Setup')]
    [string]$Scenario = 'All'
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

if ($env:OS -ne 'Windows_NT') {
    throw 'The WinUI shell smoke test requires Windows.'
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
    $prefix = $resolvedRoot + [IO.Path]::DirectorySeparatorChar
    return $resolvedPath.StartsWith($prefix, [StringComparison]::OrdinalIgnoreCase)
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

function New-CodePointString {
    param([Parameter(Mandatory = $true)] [int[]]$CodePoints)

    $builder = [Text.StringBuilder]::new()
    foreach ($codePoint in $CodePoints) {
        [void]$builder.Append([char]$codePoint)
    }
    return $builder.ToString()
}

function Format-CodePoints {
    param([AllowEmptyString()] [string]$Value)

    if ([String]::IsNullOrEmpty($Value)) {
        return ''
    }
    return (@(
        foreach ($character in $Value.ToCharArray()) {
            'U+{0:X4}' -f [int]$character
        }
    ) -join ' ')
}

function Get-TreeManifest {
    param([Parameter(Mandatory = $true)] [string]$Root)

    $resolvedRoot = Get-FullPath $Root
    $prefix = $resolvedRoot + [IO.Path]::DirectorySeparatorChar
    return @(
        Get-ChildItem -LiteralPath $resolvedRoot -Recurse -Force |
            ForEach-Object {
                $fullName = Get-FullPath $_.FullName
                Assert-Condition (
                    $fullName.StartsWith(
                        $prefix,
                        [StringComparison]::OrdinalIgnoreCase
                    )
                ) "Manifest entry escaped its root: $fullName"
                $relativePath = $fullName.Substring($prefix.Length)
                if ($_.PSIsContainer) {
                    "D`t$relativePath"
                }
                else {
                    "F`t$relativePath`t$($_.Length)"
                }
            } |
            Sort-Object
    )
}

$destinations = @(
    [pscustomobject]@{
        AutomationId = 'OverviewNavigationItem'
        HeadingAutomationId = 'OverviewPageHeading'
        Heading = New-CodePointString @(0x6982, 0x89C8)
    },
    [pscustomobject]@{
        AutomationId = 'AutomaticUnlockNavigationItem'
        HeadingAutomationId = 'AutomaticUnlockPageHeading'
        Heading = New-CodePointString @(0x81EA, 0x52A8, 0x89E3, 0x9501)
    },
    [pscustomobject]@{
        AutomationId = 'ResidentModeNavigationItem'
        HeadingAutomationId = 'ResidentModePageHeading'
        Heading = New-CodePointString @(0x9A7B, 0x7559, 0x6A21, 0x5F0F)
    },
    [pscustomobject]@{
        AutomationId = 'DiagnosticsNavigationItem'
        HeadingAutomationId = 'DiagnosticsPageHeading'
        Heading = New-CodePointString @(0x8BCA, 0x65AD, 0x4E0E, 0x7EF4, 0x62A4)
    }
)

$requiredAutomationIds = @(
    'AppTitleBar',
    'NavigationSidebar',
    'PageHost',
    'DraftRegion',
    'OverviewNavigationItem',
    'AutomaticUnlockNavigationItem',
    'ResidentModeNavigationItem',
    'DiagnosticsNavigationItem'
)
$navigationAutomationIds = @($destinations | ForEach-Object { $_.AutomationId })
$headingAutomationIds = @($destinations | ForEach-Object { $_.HeadingAutomationId })
$closeChoiceExitText = New-CodePointString @(0x9000, 0x51FA, 0x7A0B, 0x5E8F)
$sliderAutomationId = 'SidebarWidthSlider'
$sidebarMinimumWidth = 200.0
$sidebarMaximumWidth = 300.0
$sidebarPersistenceWidth = 248.0

$nativeSource = @"
using System;
using System.ComponentModel;
using System.Runtime.InteropServices;

public static class OpaWinUiShellNative
{
    private const uint MonitorDefaultToNearest = 2;
    private const uint SwpNoSize = 0x0001;
    private const uint SwpNoMove = 0x0002;
    private const uint SwpNoZOrder = 0x0004;
    private const uint SwpShowWindow = 0x0040;
    private const uint MouseEventLeftDown = 0x0002;
    private const uint MouseEventLeftUp = 0x0004;
    private const uint KeyEventKeyUp = 0x0002;
    private const int InputMouse = 0;
    private const int InputKeyboard = 1;
    private const int SwRestore = 9;
    private static readonly IntPtr HwndTopmost = new IntPtr(-1);
    private static readonly IntPtr HwndNoTopmost = new IntPtr(-2);
    private static readonly IntPtr PerMonitorAwareV2 = new IntPtr(-4);

    [StructLayout(LayoutKind.Sequential)]
    private struct Rect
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
    private struct MonitorInfo
    {
        public uint Size;
        public Rect Monitor;
        public Rect Work;
        public uint Flags;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct MouseInput
    {
        public int X;
        public int Y;
        public uint MouseData;
        public uint Flags;
        public uint Time;
        public UIntPtr ExtraInfo;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct KeyboardInput
    {
        public ushort VirtualKey;
        public ushort ScanCode;
        public uint Flags;
        public uint Time;
        public UIntPtr ExtraInfo;
    }

    [StructLayout(LayoutKind.Explicit)]
    private struct InputUnion
    {
        [FieldOffset(0)] public MouseInput Mouse;
        [FieldOffset(0)] public KeyboardInput Keyboard;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct Input
    {
        public int Type;
        public InputUnion Value;
    }

    [DllImport("user32.dll", SetLastError = true)]
    private static extern bool SetWindowPos(
        IntPtr window,
        IntPtr insertAfter,
        int x,
        int y,
        int width,
        int height,
        uint flags);

    [DllImport("user32.dll")]
    private static extern IntPtr MonitorFromWindow(IntPtr window, uint flags);

    [DllImport("user32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern bool GetMonitorInfo(IntPtr monitor, ref MonitorInfo info);

    [DllImport("user32.dll", SetLastError = true)]
    private static extern bool GetWindowRect(IntPtr window, out Rect rect);

    [DllImport("user32.dll", SetLastError = true)]
    private static extern bool GetClientRect(IntPtr window, out Rect rect);

    [DllImport("user32.dll")]
    private static extern IntPtr SetThreadDpiAwarenessContext(IntPtr context);

    [DllImport("user32.dll", SetLastError = true)]
    private static extern bool SetCursorPos(int x, int y);

    [DllImport("user32.dll", SetLastError = true)]
    private static extern bool GetCursorPos(out Point point);

    [DllImport("user32.dll", SetLastError = true)]
    private static extern uint SendInput(
        uint inputCount,
        [In] Input[] inputs,
        int inputSize);

    [DllImport("user32.dll")]
    private static extern bool ShowWindow(IntPtr window, int command);

    [DllImport("user32.dll")]
    private static extern bool BringWindowToTop(IntPtr window);

    [DllImport("user32.dll")]
    private static extern bool SetForegroundWindow(IntPtr window);

    [DllImport("user32.dll")]
    private static extern void SwitchToThisWindow(IntPtr window, bool altTab);

    [DllImport("user32.dll")]
    public static extern IntPtr GetForegroundWindow();

    [DllImport("user32.dll", SetLastError = true)]
    private static extern bool AttachThreadInput(
        uint firstThread,
        uint secondThread,
        bool attach);

    [DllImport("kernel32.dll")]
    private static extern uint GetCurrentThreadId();

    [DllImport("user32.dll")]
    public static extern uint GetDpiForWindow(IntPtr window);

    [DllImport("user32.dll", SetLastError = true)]
    public static extern int GetWindowLong(IntPtr window, int index);

    [DllImport("user32.dll")]
    public static extern IntPtr GetSystemMenu(IntPtr window, bool revert);

    [DllImport("user32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    public static extern bool IsWindow(IntPtr window);

    [DllImport("user32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    public static extern bool IsWindowVisible(IntPtr window);

    [DllImport("user32.dll")]
    private static extern uint GetWindowThreadProcessId(
        IntPtr window,
        out uint processId);

    public static uint GetWindowProcessId(IntPtr window)
    {
        uint processId;
        GetWindowThreadProcessId(window, out processId);
        return processId;
    }

    public static int[] SetLogicalFrame(IntPtr window, int logicalWidth, int logicalHeight)
    {
        uint dpi = GetDpiForWindow(window);
        if (dpi == 0)
        {
            throw new Win32Exception(Marshal.GetLastWin32Error(), "GetDpiForWindow failed.");
        }

        int targetClientWidth = checked((int)Math.Round(
            logicalWidth * (double)dpi / 96.0,
            MidpointRounding.AwayFromZero));
        int targetClientHeight = checked((int)Math.Round(
            logicalHeight * (double)dpi / 96.0,
            MidpointRounding.AwayFromZero));

        int outerWidth = targetClientWidth;
        int outerHeight = targetClientHeight;
        int actualClientWidth = 0;
        int actualClientHeight = 0;
        Rect actual = new Rect();

        IntPtr previousContext = SetThreadDpiAwarenessContext(PerMonitorAwareV2);
        if (previousContext == IntPtr.Zero)
        {
            throw new Win32Exception(
                Marshal.GetLastWin32Error(),
                "SetThreadDpiAwarenessContext failed.");
        }
        try
        {
            IntPtr monitor = MonitorFromWindow(window, MonitorDefaultToNearest);
            MonitorInfo info = new MonitorInfo();
            info.Size = (uint)Marshal.SizeOf(typeof(MonitorInfo));
            if (monitor == IntPtr.Zero || !GetMonitorInfo(monitor, ref info))
            {
                throw new Win32Exception(Marshal.GetLastWin32Error(), "GetMonitorInfo failed.");
            }

            for (int attempt = 0; attempt < 8; ++attempt)
            {
                int x = info.Work.Left +
                    ((info.Work.Right - info.Work.Left) - outerWidth) / 2;
                int y = info.Work.Top +
                    ((info.Work.Bottom - info.Work.Top) - outerHeight) / 2;
                if (!SetWindowPos(
                        window,
                        IntPtr.Zero,
                        x,
                        y,
                        outerWidth,
                        outerHeight,
                        SwpNoZOrder | SwpShowWindow))
                {
                    throw new Win32Exception(
                        Marshal.GetLastWin32Error(),
                        "SetWindowPos failed.");
                }

                Rect client;
                if (!GetClientRect(window, out client))
                {
                    throw new Win32Exception(
                        Marshal.GetLastWin32Error(),
                        "GetClientRect failed.");
                }
                actualClientWidth = client.Right - client.Left;
                actualClientHeight = client.Bottom - client.Top;
                if (Math.Abs(actualClientWidth * 96.0 / dpi - logicalWidth) <= 1.0 &&
                    Math.Abs(actualClientHeight * 96.0 / dpi - logicalHeight) <= 1.0)
                {
                    break;
                }
                outerWidth += targetClientWidth - actualClientWidth;
                outerHeight += targetClientHeight - actualClientHeight;
            }
            if (!GetWindowRect(window, out actual))
            {
                throw new Win32Exception(
                    Marshal.GetLastWin32Error(),
                    "GetWindowRect failed.");
            }
        }
        finally
        {
            if (previousContext != IntPtr.Zero)
            {
                SetThreadDpiAwarenessContext(previousContext);
            }
        }

        return new int[] {
            (int)dpi,
            targetClientWidth,
            targetClientHeight,
            actualClientWidth,
            actualClientHeight,
            actual.Right - actual.Left,
            actual.Bottom - actual.Top
        };
    }

    public static int[] GetPhysicalWindowBounds(IntPtr window)
    {
        IntPtr previousContext = SetThreadDpiAwarenessContext(PerMonitorAwareV2);
        if (previousContext == IntPtr.Zero)
        {
            throw new Win32Exception(
                Marshal.GetLastWin32Error(),
                "SetThreadDpiAwarenessContext failed.");
        }
        try
        {
            Rect rect;
            if (!GetWindowRect(window, out rect))
            {
                throw new Win32Exception(
                    Marshal.GetLastWin32Error(),
                    "GetWindowRect failed.");
            }
            return new int[] {
                rect.Left,
                rect.Top,
                rect.Right - rect.Left,
                rect.Bottom - rect.Top
            };
        }
        finally
        {
            if (previousContext != IntPtr.Zero)
            {
                SetThreadDpiAwarenessContext(previousContext);
            }
        }
    }

    public static bool Activate(IntPtr window)
    {
        ShowWindow(window, SwRestore);
        IntPtr foreground = GetForegroundWindow();
        if (foreground == window)
        {
            return true;
        }

        uint ignoredProcessId;
        uint foregroundThread = foreground == IntPtr.Zero
            ? 0
            : GetWindowThreadProcessId(foreground, out ignoredProcessId);
        uint targetThread = GetWindowThreadProcessId(window, out ignoredProcessId);
        uint currentThread = GetCurrentThreadId();
        bool attachedToForeground = foregroundThread != 0 &&
            foregroundThread != currentThread &&
            AttachThreadInput(currentThread, foregroundThread, true);
        bool attachedToTarget = targetThread != 0 && targetThread != currentThread &&
            AttachThreadInput(currentThread, targetThread, true);
        try
        {
            BringWindowToTop(window);
            SetWindowPos(
                window,
                HwndTopmost,
                0,
                0,
                0,
                0,
                SwpNoMove | SwpNoSize | SwpShowWindow);
            SetForegroundWindow(window);
        }
        finally
        {
            if (attachedToTarget)
            {
                AttachThreadInput(currentThread, targetThread, false);
            }
            if (attachedToForeground)
            {
                AttachThreadInput(currentThread, foregroundThread, false);
            }
        }
        if (GetForegroundWindow() != window)
        {
            SendKey(0x12);
            SetForegroundWindow(window);
        }
        if (GetForegroundWindow() != window)
        {
            SwitchToThisWindow(window, true);
        }
        if (GetForegroundWindow() != window)
        {
            int[] bounds = GetPhysicalWindowBounds(window);
            SendPointerClick(
                bounds[0] + bounds[2] / 2,
                bounds[1] + Math.Min(16, Math.Max(1, bounds[3] / 4)));
            SetForegroundWindow(window);
        }
        bool activated = GetForegroundWindow() == window;
        SetWindowPos(
            window,
            HwndNoTopmost,
            0,
            0,
            0,
            0,
            SwpNoMove | SwpNoSize | SwpShowWindow);
        return activated;
    }

    public static bool BeginCapture(IntPtr window)
    {
        ShowWindow(window, SwRestore);
        return SetWindowPos(
            window,
            HwndTopmost,
            0,
            0,
            0,
            0,
            SwpNoMove | SwpNoSize | SwpShowWindow) && IsWindowVisible(window);
    }

    public static void EndCapture(IntPtr window)
    {
        SetWindowPos(
            window,
            HwndNoTopmost,
            0,
            0,
            0,
            0,
            SwpNoMove | SwpNoSize | SwpShowWindow);
    }

    public static void SendPointerClick(int screenX, int screenY)
    {
        IntPtr previousContext = SetThreadDpiAwarenessContext(PerMonitorAwareV2);
        if (previousContext == IntPtr.Zero)
        {
            throw new Win32Exception(
                Marshal.GetLastWin32Error(),
                "SetThreadDpiAwarenessContext failed.");
        }
        try
        {
            if (!SetCursorPos(screenX, screenY))
            {
                throw new Win32Exception(
                    Marshal.GetLastWin32Error(),
                    "SetCursorPos failed.");
            }
            Point positionedPoint;
            if (!GetCursorPos(out positionedPoint) ||
                Math.Abs(positionedPoint.X - screenX) > 2 ||
                Math.Abs(positionedPoint.Y - screenY) > 2)
            {
                throw new InvalidOperationException(
                    "SetCursorPos did not reach the requested screen point.");
            }

            Input[] inputs = new Input[2];
            inputs[0].Type = InputMouse;
            inputs[0].Value.Mouse.Flags = MouseEventLeftDown;
            inputs[1].Type = InputMouse;
            inputs[1].Value.Mouse.Flags = MouseEventLeftUp;
            uint sent = SendInput(
                (uint)inputs.Length,
                inputs,
                Marshal.SizeOf(typeof(Input)));
            if (sent != inputs.Length)
            {
                throw new Win32Exception(
                    Marshal.GetLastWin32Error(),
                    "Pointer SendInput failed.");
            }
            Point actualPoint;
            if (!GetCursorPos(out actualPoint) ||
                Math.Abs(actualPoint.X - screenX) > 2 ||
                Math.Abs(actualPoint.Y - screenY) > 2)
            {
                throw new InvalidOperationException(
                    "Pointer SendInput did not reach the requested screen point.");
            }
        }
        finally
        {
            SetThreadDpiAwarenessContext(previousContext);
        }
    }

    public static IntPtr EnterPhysicalCoordinateContext()
    {
        IntPtr previousContext = SetThreadDpiAwarenessContext(PerMonitorAwareV2);
        if (previousContext == IntPtr.Zero)
        {
            throw new Win32Exception(
                Marshal.GetLastWin32Error(),
                "SetThreadDpiAwarenessContext failed.");
        }
        return previousContext;
    }

    public static void RestoreCoordinateContext(IntPtr previousContext)
    {
        if (previousContext != IntPtr.Zero)
        {
            SetThreadDpiAwarenessContext(previousContext);
        }
    }

    public static void SendKey(ushort virtualKey)
    {
        Input[] inputs = new Input[2];
        inputs[0].Type = InputKeyboard;
        inputs[0].Value.Keyboard.VirtualKey = virtualKey;
        inputs[1].Type = InputKeyboard;
        inputs[1].Value.Keyboard.VirtualKey = virtualKey;
        inputs[1].Value.Keyboard.Flags = KeyEventKeyUp;
        uint sent = SendInput((uint)inputs.Length, inputs, Marshal.SizeOf(typeof(Input)));
        if (sent != inputs.Length)
        {
            throw new Win32Exception(Marshal.GetLastWin32Error(), "Keyboard SendInput failed.");
        }
    }
}
"@

Add-Type -TypeDefinition $nativeSource
Add-Type -AssemblyName UIAutomationClient
Add-Type -AssemblyName System.Drawing
Add-Type -AssemblyName UIAutomationTypes

$focusRecorderSource = @"
using System;
using System.Collections.Concurrent;
using System.Text;
using System.Windows.Automation;

public static class OpaWinUiFocusRecorder
{
    private sealed class Record
    {
        public int ProcessId;
        public string AutomationId;
        public string ControlType;
    }

    private static readonly ConcurrentQueue<Record> Records =
        new ConcurrentQueue<Record>();
    private static AutomationFocusChangedEventHandler handler;

    public static void Start()
    {
        Stop();
        Record ignored;
        while (Records.TryDequeue(out ignored))
        {
        }
        handler = OnFocusChanged;
        Automation.AddAutomationFocusChangedEventHandler(handler);
    }

    public static void Stop()
    {
        if (handler != null)
        {
            Automation.RemoveAutomationFocusChangedEventHandler(handler);
            handler = null;
        }
    }

    public static bool SawFocus(int processId, string automationId)
    {
        foreach (Record record in Records.ToArray())
        {
            if (record.ProcessId == processId &&
                String.Equals(record.AutomationId, automationId,
                    StringComparison.Ordinal))
            {
                return true;
            }
        }
        return false;
    }

    public static string Describe(int processId)
    {
        StringBuilder result = new StringBuilder();
        foreach (Record record in Records.ToArray())
        {
            if (record.ProcessId != processId)
            {
                continue;
            }
            if (result.Length != 0)
            {
                result.Append(';');
            }
            result.Append(record.AutomationId);
            result.Append('|');
            result.Append(record.ControlType);
        }
        return result.ToString();
    }

    private static void OnFocusChanged(
        object sender,
        AutomationFocusChangedEventArgs eventArguments)
    {
        try
        {
            AutomationElement element = sender as AutomationElement;
            if (element == null)
            {
                return;
            }
            AutomationElement.AutomationElementInformation current = element.Current;
            Records.Enqueue(new Record
            {
                ProcessId = current.ProcessId,
                AutomationId = current.AutomationId,
                ControlType = current.ControlType.ProgrammaticName,
            });
        }
        catch
        {
        }
    }
}
"@

Add-Type `
    -TypeDefinition $focusRecorderSource `
    -ReferencedAssemblies @('UIAutomationClient', 'UIAutomationTypes')

function New-AppProcess {
    param(
        [Parameter(Mandatory = $true)] [string]$Executable,
        [Parameter(Mandatory = $true)] [string]$Arguments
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
        Write-Warning (
            "Could not stop smoke process $($Process.Id): " +
            $_.Exception.Message
        )
    }
}

function Wait-MainWindow {
    param(
        [Parameter(Mandatory = $true)] [Diagnostics.Process]$Process,
        [int]$TimeoutSeconds = 15
    )

    $deadline = [DateTime]::UtcNow.AddSeconds($TimeoutSeconds)
    do {
        Start-Sleep -Milliseconds 100
        $Process.Refresh()
        if (-not $Process.HasExited -and $Process.MainWindowHandle -ne 0) {
            $window = [IntPtr]$Process.MainWindowHandle
            if ([OpaWinUiShellNative]::IsWindow($window) -and
                [OpaWinUiShellNative]::IsWindowVisible($window)) {
                Assert-Condition (
                    [OpaWinUiShellNative]::GetWindowProcessId($window) -eq
                    [uint32]$Process.Id
                ) 'The Management Window handle belongs to another process.'
                return $window
            }
        }
    } while (-not $Process.HasExited -and [DateTime]::UtcNow -lt $deadline)

    if ($Process.HasExited) {
        throw "The shell process exited before showing a window: $($Process.ExitCode)"
    }
    throw 'The shell process did not show a visible Management Window.'
}

function Wait-AutomationElementKeyboardFocus {
    param(
        [Parameter(Mandatory = $true)] [IntPtr]$Window,
        [Parameter(Mandatory = $true)] [int]$ProcessId,
        [Parameter(Mandatory = $true)] [string]$AutomationId,
        [int]$TimeoutSeconds = 10
    )

    Assert-Condition (
        [OpaWinUiShellNative]::Activate($Window)
    ) 'Could not foreground the Management Window for setup focus verification.'

    $deadline = [DateTime]::UtcNow.AddSeconds($TimeoutSeconds)
    $lastObservation = 'The element was not found.'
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
            if ($null -ne $element) {
                $hasFocus = $element.Current.HasKeyboardFocus
                $lastObservation = "HasKeyboardFocus=$hasFocus."
                if ($hasFocus) {
                    return "${AutomationId}:current"
                }
            }
            if ([OpaWinUiFocusRecorder]::SawFocus($ProcessId, $AutomationId)) {
                return "${AutomationId}:event"
            }
        }
        catch {
            $lastObservation = $_.Exception.Message
        }
        Start-Sleep -Milliseconds 100
    } while ([DateTime]::UtcNow -lt $deadline)

    try {
        $focused = [Windows.Automation.AutomationElement]::FocusedElement
        if ($null -ne $focused) {
            $lastObservation +=
                " GlobalFocusedAutomationId=$($focused.Current.AutomationId); " +
                "ControlType=$($focused.Current.ControlType.ProgrammaticName)."
        }
    }
    catch {
        $lastObservation += " Global focus inspection failed: $($_.Exception.Message)"
    }

    throw (
        "Automation element $AutomationId did not receive keyboard focus. " +
        $lastObservation + ' Process focus trace: ' +
        [OpaWinUiFocusRecorder]::Describe($ProcessId)
    )
}

function Format-Rectangle {
    param([Parameter(Mandatory = $true)]$Rectangle)

    return ('{0:F1},{1:F1},{2:F1},{3:F1}' -f
        $Rectangle.X,
        $Rectangle.Y,
        $Rectangle.Width,
        $Rectangle.Height)
}

function Test-RectangleContains {
    param(
        [Parameter(Mandatory = $true)]$Outer,
        [Parameter(Mandatory = $true)]$Inner,
        [double]$Tolerance = 1.0
    )

    return $Inner.Left -ge $Outer.Left - $Tolerance -and
        $Inner.Top -ge $Outer.Top - $Tolerance -and
        $Inner.Right -le $Outer.Right + $Tolerance -and
        $Inner.Bottom -le $Outer.Bottom + $Tolerance
}

function Get-RectangleOverlap {
    param(
        [Parameter(Mandatory = $true)]$First,
        [Parameter(Mandatory = $true)]$Second
    )

    return [pscustomobject]@{
        Width = [Math]::Max(
            0.0,
            [Math]::Min($First.Right, $Second.Right) -
                [Math]::Max($First.Left, $Second.Left)
        )
        Height = [Math]::Max(
            0.0,
            [Math]::Min($First.Bottom, $Second.Bottom) -
                [Math]::Max($First.Top, $Second.Top)
        )
    }
}

function Get-ShellSnapshot {
    param([Parameter(Mandatory = $true)] [IntPtr]$Window)

    $errors = [Collections.Generic.List[string]]::new()
    $records = @{}
    $root = $null
    $rootBounds = $null
    try {
        $root = [Windows.Automation.AutomationElement]::FromHandle($Window)
    }
    catch {
        [void]$errors.Add("Could not create the UIA root: $($_.Exception.Message)")
    }
    if ($null -eq $root) {
        [void]$errors.Add('The UIA root is unavailable.')
        return [pscustomobject]@{
            Valid = $false
            Errors = @($errors)
            Signature = ''
            Elements = @{}
            RootBounds = $null
            PaneToggleElement = $null
            SliderOnscreen = $false
            SliderRangeSupported = $false
            SliderMinimum = [double]::NaN
            SliderMaximum = [double]::NaN
            SliderValue = [double]::NaN
            SelectedIds = @()
            Heading = ''
        }
    }

    try {
        $rootBounds = $root.Current.BoundingRectangle
        if ($rootBounds.IsEmpty -or
            $rootBounds.Width -le 0.0 -or $rootBounds.Height -le 0.0) {
            [void]$errors.Add('The UIA root has empty bounds.')
        }
    }
    catch {
        [void]$errors.Add("Could not inspect the UIA root: $($_.Exception.Message)")
    }

    $allElements = $null
    try {
        $allElements = $root.FindAll(
            [Windows.Automation.TreeScope]::Descendants,
            [Windows.Automation.Condition]::TrueCondition
        )
    }
    catch {
        [void]$errors.Add("Could not enumerate the UIA tree: $($_.Exception.Message)")
    }

    $wantedIds = @($requiredAutomationIds) +
        $sliderAutomationId +
        $headingAutomationIds
    $matches = @{}
    foreach ($wantedId in $wantedIds) {
        $matches[$wantedId] = [Collections.Generic.List[object]]::new()
    }
    if ($null -ne $allElements) {
        for ($index = 0; $index -lt $allElements.Count; $index++) {
            try {
                $element = $allElements.Item($index)
                $automationId = $element.Current.AutomationId
                if ($wantedIds -contains $automationId) {
                    [void]$matches[$automationId].Add($element)
                }
            }
            catch {
                # A transient element may disappear while the tree is sampled.
            }
        }
    }

    foreach ($automationId in $requiredAutomationIds) {
        $elements = $matches[$automationId]
        if ($elements.Count -ne 1) {
            [void]$errors.Add(
                "Expected one visible $automationId element; found $($elements.Count)."
            )
            continue
        }
        try {
            $element = $elements[0]
            $current = $element.Current
            $bounds = $current.BoundingRectangle
            if ($current.IsOffscreen -or $bounds.IsEmpty -or
                $bounds.Width -le 0.0 -or $bounds.Height -le 0.0) {
                [void]$errors.Add("$automationId is offscreen or has empty bounds.")
                continue
            }
            $records[$automationId] = [pscustomobject]@{
                Element = $element
                Bounds = $bounds
                Name = $current.Name
            }
        }
        catch {
            [void]$errors.Add(
                "Could not inspect ${automationId}: $($_.Exception.Message)"
            )
        }
    }

    $visibleHeadingRecords = [Collections.Generic.List[object]]::new()
    foreach ($automationId in $headingAutomationIds) {
        $elements = $matches[$automationId]
        if ($elements.Count -gt 1) {
            [void]$errors.Add(
                "Expected at most one $automationId element; found " +
                "$($elements.Count)."
            )
        }
        foreach ($element in $elements) {
            try {
                $current = $element.Current
                $bounds = $current.BoundingRectangle
                if (-not $current.IsOffscreen -and
                    -not $bounds.IsEmpty -and
                    $bounds.Width -gt 0.0 -and
                    $bounds.Height -gt 0.0) {
                    [void]$visibleHeadingRecords.Add([pscustomobject]@{
                        Element = $element
                        Bounds = $bounds
                        Name = $current.Name
                        AutomationId = $automationId
                    })
                }
            }
            catch {
                [void]$errors.Add(
                    "Could not inspect ${automationId}: $($_.Exception.Message)"
                )
            }
        }
    }
    if ($visibleHeadingRecords.Count -ne 1) {
        [void]$errors.Add(
            'Expected exactly one visible page heading; found ' +
            "$($visibleHeadingRecords.Count)."
        )
    }
    else {
        $records['DestinationHeading'] = $visibleHeadingRecords[0]
    }

    $sliderOnscreen = $false
    $sliderBounds = ''
    $sliderRectangle = $null
    $sliderRangeSupported = $false
    $sliderMinimum = [double]::NaN
    $sliderMaximum = [double]::NaN
    $sliderValue = [double]::NaN
    $sliderElements = $matches[$sliderAutomationId]
    if ($sliderElements.Count -gt 1) {
        [void]$errors.Add(
            "Expected at most one $sliderAutomationId element; found " +
            "$($sliderElements.Count)."
        )
    }
    elseif ($sliderElements.Count -eq 1) {
        try {
            $sliderCurrent = $sliderElements[0].Current
            $sliderRectangle = $sliderCurrent.BoundingRectangle
            $sliderOnscreen = -not $sliderCurrent.IsOffscreen -and
                -not $sliderRectangle.IsEmpty -and
                $sliderRectangle.Width -gt 0.0 -and
                $sliderRectangle.Height -gt 0.0
            if ($sliderOnscreen) {
                $sliderBounds = Format-Rectangle $sliderRectangle
                try {
                    $rangeObject = $sliderElements[0].GetCurrentPattern(
                        [Windows.Automation.RangeValuePattern]::Pattern
                    )
                    $range = [Windows.Automation.RangeValuePattern]$rangeObject
                    $sliderRangeSupported = $true
                    $sliderMinimum = $range.Current.Minimum
                    $sliderMaximum = $range.Current.Maximum
                    $sliderValue = $range.Current.Value
                    if ($range.Current.IsReadOnly) {
                        [void]$errors.Add(
                            'SidebarWidthSlider RangeValuePattern is read-only.'
                        )
                    }
                    if ([Math]::Abs(
                        $sliderMinimum - $sidebarMinimumWidth
                    ) -gt 0.01 -or [Math]::Abs(
                        $sliderMaximum - $sidebarMaximumWidth
                    ) -gt 0.01) {
                        [void]$errors.Add(
                            'SidebarWidthSlider exposed an unexpected range: ' +
                            "$sliderMinimum..$sliderMaximum."
                        )
                    }
                    if ($sliderValue -lt $sliderMinimum -or
                        $sliderValue -gt $sliderMaximum) {
                        [void]$errors.Add(
                            "SidebarWidthSlider value $sliderValue is outside its range."
                        )
                    }
                }
                catch {
                    [void]$errors.Add(
                        'SidebarWidthSlider does not expose a writable ' +
                        "RangeValuePattern: $($_.Exception.Message)"
                    )
                }
            }
        }
        catch {
            [void]$errors.Add(
                "Could not inspect ${sliderAutomationId}: $($_.Exception.Message)"
            )
        }
    }

    $selectedIds = [Collections.Generic.List[string]]::new()
    foreach ($automationId in $navigationAutomationIds) {
        if (-not $records.ContainsKey($automationId)) {
            continue
        }
        try {
            $patternObject = $records[$automationId].Element.GetCurrentPattern(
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

    $paneToggleElement = $null
    if ($records.ContainsKey('AppTitleBar')) {
        try {
            $buttonCondition = [Windows.Automation.PropertyCondition]::new(
                [Windows.Automation.AutomationElement]::ControlTypeProperty,
                [Windows.Automation.ControlType]::Button
            )
            $buttons = $records['AppTitleBar'].Element.FindAll(
                [Windows.Automation.TreeScope]::Descendants,
                $buttonCondition
            )
            $toggleCandidates = [Collections.Generic.List[object]]::new()
            $titleBounds = $records['AppTitleBar'].Bounds
            foreach ($button in $buttons) {
                try {
                    $buttonCurrent = $button.Current
                    $buttonBounds = $buttonCurrent.BoundingRectangle
                    if (-not $buttonCurrent.IsOffscreen -and
                        -not $buttonBounds.IsEmpty -and
                        $buttonBounds.Width -gt 0.0 -and
                        $buttonBounds.Height -gt 0.0 -and
                        ($buttonBounds.Left + $buttonBounds.Width / 2.0) -lt
                            ($titleBounds.Left + $titleBounds.Width / 2.0)) {
                        [void]$button.GetCurrentPattern(
                            [Windows.Automation.InvokePattern]::Pattern
                        )
                        [void]$toggleCandidates.Add($button)
                    }
                }
                catch {
                    # Ignore template buttons that are hidden or not invokable.
                }
            }
            if ($toggleCandidates.Count -ne 1) {
                [void]$errors.Add(
                    'Expected exactly one visible invokable pane toggle in ' +
                    "AppTitleBar; found $($toggleCandidates.Count)."
                )
            }
            else {
                $paneToggleElement = $toggleCandidates[0]
            }
        }
        catch {
            [void]$errors.Add(
                "Could not inspect the AppTitleBar pane toggle: $($_.Exception.Message)"
            )
        }
    }

    if ($null -ne $rootBounds) {
        foreach ($automationId in @(
            'AppTitleBar',
            'NavigationSidebar',
            'PageHost',
            'DraftRegion'
        )) {
            if ($records.ContainsKey($automationId) -and
                -not (Test-RectangleContains `
                    -Outer $rootBounds `
                    -Inner $records[$automationId].Bounds)) {
                [void]$errors.Add("$automationId escapes the Management Window bounds.")
            }
        }
    }

    if ($records.ContainsKey('NavigationSidebar')) {
        $navigationBounds = $records['NavigationSidebar'].Bounds
        foreach ($automationId in @('PageHost', 'DraftRegion')) {
            if ($records.ContainsKey($automationId) -and
                -not (Test-RectangleContains `
                    -Outer $navigationBounds `
                    -Inner $records[$automationId].Bounds)) {
                [void]$errors.Add(
                    "$automationId is clipped outside NavigationSidebar."
                )
            }
        }

        $sidebarRightEdges = [Collections.Generic.List[double]]::new()
        foreach ($automationId in $navigationAutomationIds) {
            if ($records.ContainsKey($automationId)) {
                [void]$sidebarRightEdges.Add(
                    $records[$automationId].Bounds.Right
                )
            }
        }
        if ($sliderOnscreen -and $null -ne $sliderRectangle) {
            [void]$sidebarRightEdges.Add($sliderRectangle.Right)
        }
        if ($sidebarRightEdges.Count -ne 0) {
            $sidebarContentRight = (
                $sidebarRightEdges | Measure-Object -Maximum
            ).Maximum
            foreach ($automationId in @('PageHost', 'DraftRegion')) {
                if ($records.ContainsKey($automationId) -and
                    $records[$automationId].Bounds.Left -lt
                        $sidebarContentRight - 1.0) {
                    [void]$errors.Add(
                        "$automationId overlaps the Navigation Sidebar content."
                    )
                }
            }
        }
    }

    if ($records.ContainsKey('AppTitleBar') -and
        $records.ContainsKey('NavigationSidebar')) {
        $titleNavigationOverlap = Get-RectangleOverlap `
            -First $records['AppTitleBar'].Bounds `
            -Second $records['NavigationSidebar'].Bounds
        if ($titleNavigationOverlap.Width -gt 0.5 -and
            $titleNavigationOverlap.Height -gt 0.5) {
            [void]$errors.Add('AppTitleBar overlaps NavigationSidebar.')
        }
        if ($records['NavigationSidebar'].Bounds.Top -lt
            $records['AppTitleBar'].Bounds.Bottom - 1.0) {
            [void]$errors.Add('NavigationSidebar is not laid out below AppTitleBar.')
        }
    }

    if ($records.ContainsKey('PageHost') -and $records.ContainsKey('DraftRegion')) {
        $pageBounds = $records['PageHost'].Bounds
        $draftBounds = $records['DraftRegion'].Bounds
        $pageDraftOverlap = Get-RectangleOverlap `
            -First $pageBounds `
            -Second $draftBounds
        if ($pageDraftOverlap.Width -gt 0.5 -and
            $pageDraftOverlap.Height -gt 0.5) {
            [void]$errors.Add('PageHost overlaps DraftRegion.')
        }
        if ($pageDraftOverlap.Width -le 0.5) {
            [void]$errors.Add(
                'PageHost and DraftRegion do not share the content column.'
            )
        }
        if ($draftBounds.Top -lt $pageBounds.Bottom - 1.0) {
            [void]$errors.Add('DraftRegion is not laid out below PageHost.')
        }
    }

    $heading = if ($records.ContainsKey('DestinationHeading')) {
        [string]$records['DestinationHeading'].Name
    }
    else {
        ''
    }
    $signatureParts = [Collections.Generic.List[string]]::new()
    foreach ($automationId in @($requiredAutomationIds) + 'DestinationHeading') {
        if ($records.ContainsKey($automationId)) {
            [void]$signatureParts.Add(
                $automationId + '=' +
                (Format-Rectangle $records[$automationId].Bounds)
            )
        }
    }
    [void]$signatureParts.Add("slider=$sliderOnscreen,$sliderBounds")
    [void]$signatureParts.Add(
        "range=$sliderRangeSupported,$sliderMinimum,$sliderValue,$sliderMaximum"
    )
    [void]$signatureParts.Add('selected=' + (@($selectedIds) -join ','))
    [void]$signatureParts.Add('heading=' + (Format-CodePoints $heading))

    return [pscustomobject]@{
        Valid = $errors.Count -eq 0
        Errors = @($errors)
        Signature = $signatureParts -join ';'
        Elements = $records
        RootBounds = $rootBounds
        PaneToggleElement = $paneToggleElement
        SliderOnscreen = $sliderOnscreen
        SliderRangeSupported = $sliderRangeSupported
        SliderMinimum = $sliderMinimum
        SliderMaximum = $sliderMaximum
        SliderValue = $sliderValue
        SelectedIds = @($selectedIds)
        Heading = $heading
    }
}

function Wait-StableShell {
    param(
        [Parameter(Mandatory = $true)] [IntPtr]$Window,
        [Parameter(Mandatory = $true)] [bool]$ExpectSliderOnscreen,
        [Parameter(Mandatory = $true)] [string]$ExpectedSelectedId,
        [Parameter(Mandatory = $true)] [string]$ExpectedHeading,
        [double]$ExpectedSidebarWidth = [double]::NaN,
        [int]$TimeoutSeconds = 12
    )

    $deadline = [DateTime]::UtcNow.AddSeconds($TimeoutSeconds)
    $stableSamples = 0
    $previousSignature = ''
    $lastDetails = 'No UIA sample was collected.'
    do {
        $snapshot = Get-ShellSnapshot $Window
        $sampleErrors = [Collections.Generic.List[string]]::new()
        foreach ($errorMessage in $snapshot.Errors) {
            [void]$sampleErrors.Add($errorMessage)
        }
        if ($snapshot.SliderOnscreen -ne $ExpectSliderOnscreen) {
            [void]$sampleErrors.Add(
                "SidebarWidthSlider onscreen=$($snapshot.SliderOnscreen), " +
                "expected $ExpectSliderOnscreen."
            )
        }
        if ($ExpectSliderOnscreen -and
            -not $snapshot.SliderRangeSupported) {
            [void]$sampleErrors.Add(
                'SidebarWidthSlider did not expose RangeValuePattern.'
            )
        }
        if (-not [double]::IsNaN($ExpectedSidebarWidth) -and
            ([double]::IsNaN($snapshot.SliderValue) -or
            [Math]::Abs(
                $snapshot.SliderValue - $ExpectedSidebarWidth
            ) -gt 0.5)) {
            [void]$sampleErrors.Add(
                "Sidebar width was $($snapshot.SliderValue); " +
                "expected $ExpectedSidebarWidth."
            )
        }
        if ($snapshot.SelectedIds.Count -ne 1 -or
            $snapshot.SelectedIds[0] -ne $ExpectedSelectedId) {
            [void]$sampleErrors.Add(
                'Selected destination was ' +
                (@($snapshot.SelectedIds) -join ',') +
                "; expected $ExpectedSelectedId."
            )
        }
        if ($snapshot.Heading -cne $ExpectedHeading) {
            [void]$sampleErrors.Add(
                'Destination heading was [' +
                (Format-CodePoints $snapshot.Heading) +
                ']; expected [' +
                (Format-CodePoints $ExpectedHeading) +
                '].'
            )
        }

        if ($sampleErrors.Count -eq 0) {
            if ($snapshot.Signature -ceq $previousSignature) {
                $stableSamples++
            }
            else {
                $previousSignature = $snapshot.Signature
                $stableSamples = 1
            }
            if ($stableSamples -ge 3) {
                return $snapshot
            }
            $lastDetails = "Only $stableSamples consecutive stable UIA samples were observed."
        }
        else {
            $stableSamples = 0
            $previousSignature = ''
            $lastDetails = @($sampleErrors) -join ' '
        }
        Start-Sleep -Milliseconds 150
    } while ([DateTime]::UtcNow -lt $deadline)

    throw "The WinUI shell did not reach a stable valid state. $lastDetails"
}

function Assert-WindowChrome {
    param([Parameter(Mandatory = $true)] [IntPtr]$Window)

    $style = [OpaWinUiShellNative]::GetWindowLong($Window, -16)
    $requiredStyles = [ordered]@{
        WS_CAPTION = 0x00C00000
        WS_SYSMENU = 0x00080000
        WS_THICKFRAME = 0x00040000
        WS_MINIMIZEBOX = 0x00020000
        WS_MAXIMIZEBOX = 0x00010000
    }
    foreach ($entry in $requiredStyles.GetEnumerator()) {
        Assert-Condition (
            ($style -band [int]$entry.Value) -eq [int]$entry.Value
        ) "The Management Window is missing $($entry.Key)."
    }
    Assert-Condition (
        [OpaWinUiShellNative]::GetSystemMenu($Window, $false) -ne [IntPtr]::Zero
    ) 'The Management Window does not expose a native system menu.'
    return '0x{0:X8}' -f $style
}

function Get-UniqueAutomationElement {
    param(
        [Parameter(Mandatory = $true)] [IntPtr]$Window,
        [Parameter(Mandatory = $true)] [string]$AutomationId
    )

    $root = [Windows.Automation.AutomationElement]::FromHandle($Window)
    Assert-Condition ($null -ne $root) 'The UIA root disappeared.'
    $condition = [Windows.Automation.PropertyCondition]::new(
        [Windows.Automation.AutomationElement]::AutomationIdProperty,
        $AutomationId
    )
    $elements = $root.FindAll(
        [Windows.Automation.TreeScope]::Descendants,
        $condition
    )
    Assert-Condition (
        $elements.Count -eq 1
    ) "Expected one $AutomationId element; found $($elements.Count)."
    return $elements.Item(0)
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
    ) "$Label returned exit code $($Process.ExitCode)."
}

function Select-DestinationWithUia {
    param(
        [Parameter(Mandatory = $true)] [IntPtr]$Window,
        [Parameter(Mandatory = $true)] [string]$AutomationId
    )

    $element = Get-UniqueAutomationElement $Window $AutomationId
    $patternObject = $element.GetCurrentPattern(
        [Windows.Automation.SelectionItemPattern]::Pattern
    )
    $pattern = [Windows.Automation.SelectionItemPattern]$patternObject
    $pattern.Select()
}

function Invoke-AutomationElementWithPointer {
    param(
        [Parameter(Mandatory = $true)] [IntPtr]$Window,
        [Parameter(Mandatory = $true)]
        [Windows.Automation.AutomationElement]$Element,
        [Parameter(Mandatory = $true)] [string]$Label
    )

    $pointSource = 'UIA.GetClickablePoint'
    try {
        $point = $Element.GetClickablePoint()
    }
    catch {
        $failureMessage = $_.Exception.Message
        try {
            $current = $Element.Current
            $bounds = $current.BoundingRectangle
            Assert-Condition (
                -not $current.IsOffscreen -and
                -not $bounds.IsEmpty -and
                $bounds.Width -gt 0.0 -and
                $bounds.Height -gt 0.0
            ) "$Label has no visible bounds for pointer fallback."
            $point = [System.Windows.Point]::new(
                $bounds.Left + $bounds.Width / 2.0,
                $bounds.Top + $bounds.Height / 2.0
            )
            $pointSource = 'BoundingRectangleFallback'
        }
        catch {
            throw (
                "$Label did not expose a usable pointer point. " +
                "GetClickablePoint: $failureMessage Fallback: " +
                $_.Exception.Message
            )
        }
        Write-Warning (
            "$Label GetClickablePoint was unavailable; using its " +
            "visible BoundingRectangle center. Provider error: $failureMessage"
        )
    }
    Assert-Condition (
        [OpaWinUiShellNative]::BeginCapture($Window)
    ) 'Could not bring the Management Window forward for pointer input.'
    try {
        [OpaWinUiShellNative]::SendPointerClick(
            [int][Math]::Round($point.X),
            [int][Math]::Round($point.Y)
        )
        Start-Sleep -Milliseconds 100
    }
    finally {
        [OpaWinUiShellNative]::EndCapture($Window)
    }
    return $pointSource
}

function Select-DestinationWithPointer {
    param(
        [Parameter(Mandatory = $true)] [IntPtr]$Window,
        [Parameter(Mandatory = $true)] [string]$AutomationId
    )

    $element = Get-UniqueAutomationElement $Window $AutomationId
    return Invoke-AutomationElementWithPointer `
        -Window $Window `
        -Element $element `
        -Label $AutomationId
}

function Move-DestinationWithKeyboard {
    param(
        [Parameter(Mandatory = $true)] [IntPtr]$Window,
        [Parameter(Mandatory = $true)] [string]$CurrentAutomationId,
        [Parameter(Mandatory = $true)] [ValidateSet('Up', 'Down')]
        [string]$Direction
    )

    $element = Get-UniqueAutomationElement $Window $CurrentAutomationId
    Assert-Condition (
        [OpaWinUiShellNative]::Activate($Window)
    ) 'Could not foreground the Management Window for keyboard input.'
    try {
        $element.SetFocus()
    }
    catch {
        throw (
            "$CurrentAutomationId rejected UIA SetFocus for keyboard input: " +
            $_.Exception.Message
        )
    }
    Start-Sleep -Milliseconds 100
    $virtualKey = if ($Direction -eq 'Up') { 0x26 } else { 0x28 }
    [OpaWinUiShellNative]::SendKey([uint16]$virtualKey)
}

function Get-PaneToggleButton {
    param([Parameter(Mandatory = $true)] [IntPtr]$Window)

    $snapshot = Get-ShellSnapshot $Window
    Assert-Condition (
        $null -ne $snapshot.PaneToggleElement
    ) 'The AppTitleBar pane toggle is unavailable.'
    return $snapshot.PaneToggleElement
}

function Invoke-PaneToggleWithKeyboard {
    param([Parameter(Mandatory = $true)] [IntPtr]$Window)

    $button = Get-PaneToggleButton $Window
    Assert-Condition (
        [OpaWinUiShellNative]::Activate($Window)
    ) 'Could not foreground the Management Window for pane-toggle keyboard input.'
    $button.SetFocus()
    Start-Sleep -Milliseconds 100
    [OpaWinUiShellNative]::SendKey([uint16]0x20)
}

function Invoke-PaneToggleWithUia {
    param([Parameter(Mandatory = $true)] [IntPtr]$Window)

    $button = Get-PaneToggleButton $Window
    $patternObject = $button.GetCurrentPattern(
        [Windows.Automation.InvokePattern]::Pattern
    )
    $pattern = [Windows.Automation.InvokePattern]$patternObject
    $pattern.Invoke()
}

function Set-SidebarWidthWithPointer {
    param(
        [Parameter(Mandatory = $true)] [IntPtr]$Window,
        [Parameter(Mandatory = $true)] [double]$TargetWidth
    )

    $slider = Get-UniqueAutomationElement $Window $sliderAutomationId
    $current = $slider.Current
    $bounds = $current.BoundingRectangle
    Assert-Condition (
        -not $current.IsOffscreen -and
        -not $bounds.IsEmpty -and
        $bounds.Width -gt 24.0 -and
        $bounds.Height -gt 0.0
    ) 'SidebarWidthSlider has no usable pointer bounds.'
    $fraction = ($TargetWidth - $sidebarMinimumWidth) /
        ($sidebarMaximumWidth - $sidebarMinimumWidth)
    Assert-Condition (
        $fraction -ge 0.0 -and $fraction -le 1.0
    ) "Pointer width target $TargetWidth is outside the Sidebar range."
    $trackInset = [Math]::Min(12.0, $bounds.Width / 8.0)
    $screenX = $bounds.Left + $trackInset +
        $fraction * ($bounds.Width - 2.0 * $trackInset)
    $screenY = $bounds.Top + $bounds.Height / 2.0

    Assert-Condition (
        [OpaWinUiShellNative]::BeginCapture($Window)
    ) 'Could not bring the Management Window forward for Sidebar pointer input.'
    try {
        [OpaWinUiShellNative]::SendPointerClick(
            [int][Math]::Round($screenX),
            [int][Math]::Round($screenY)
        )
        Start-Sleep -Milliseconds 100
    }
    finally {
        [OpaWinUiShellNative]::EndCapture($Window)
    }
}

function Set-SidebarWidthWithUia {
    param(
        [Parameter(Mandatory = $true)] [IntPtr]$Window,
        [Parameter(Mandatory = $true)] [double]$Value
    )

    $slider = Get-UniqueAutomationElement $Window $sliderAutomationId
    $patternObject = $slider.GetCurrentPattern(
        [Windows.Automation.RangeValuePattern]::Pattern
    )
    $pattern = [Windows.Automation.RangeValuePattern]$patternObject
    Assert-Condition (
        -not $pattern.Current.IsReadOnly
    ) 'SidebarWidthSlider RangeValuePattern is read-only.'
    $pattern.SetValue($Value)
}

function Adjust-SidebarWidthWithKeyboard {
    param(
        [Parameter(Mandatory = $true)] [IntPtr]$Window,
        [ValidateSet('Left', 'Right')] [string]$Direction = 'Right'
    )

    $slider = Get-UniqueAutomationElement $Window $sliderAutomationId
    Assert-Condition (
        [OpaWinUiShellNative]::Activate($Window)
    ) 'Could not foreground the Management Window for Sidebar keyboard input.'
    $slider.SetFocus()
    Start-Sleep -Milliseconds 100
    $virtualKey = if ($Direction -eq 'Left') { 0x25 } else { 0x27 }
    [OpaWinUiShellNative]::SendKey([uint16]$virtualKey)
}

function Save-WindowScreenshot {
    param(
        [Parameter(Mandatory = $true)] [IntPtr]$Window,
        [Parameter(Mandatory = $true)] [string]$Path
    )

    Assert-Condition (
        [OpaWinUiShellNative]::BeginCapture($Window)
    ) 'Could not bring the Management Window forward for screenshot capture.'
    Start-Sleep -Milliseconds 200
    $coordinateContext = [IntPtr]::Zero
    $bitmap = $null
    $graphics = $null
    try {
        $coordinateContext =
            [OpaWinUiShellNative]::EnterPhysicalCoordinateContext()
        $bounds = [OpaWinUiShellNative]::GetPhysicalWindowBounds($Window)
        Assert-Condition (
            $bounds[2] -gt 0 -and $bounds[3] -gt 0
        ) 'The Management Window has invalid screenshot bounds.'
        $bitmap = [Drawing.Bitmap]::new(
            $bounds[2],
            $bounds[3],
            [Drawing.Imaging.PixelFormat]::Format32bppArgb
        )
        $graphics = [Drawing.Graphics]::FromImage($bitmap)
        $graphics.CopyFromScreen(
            $bounds[0],
            $bounds[1],
            0,
            0,
            [Drawing.Size]::new($bounds[2], $bounds[3]),
            [Drawing.CopyPixelOperation]::SourceCopy
        )
        $bitmap.Save($Path, [Drawing.Imaging.ImageFormat]::Png)
    }
    catch {
        throw "Could not capture ${Path}: $($_.Exception.Message)"
    }
    finally {
        if ($null -ne $graphics) {
            $graphics.Dispose()
        }
        if ($null -ne $bitmap) {
            $bitmap.Dispose()
        }
        [OpaWinUiShellNative]::RestoreCoordinateContext($coordinateContext)
        [OpaWinUiShellNative]::EndCapture($Window)
    }
    Assert-Condition (
        (Test-Path -LiteralPath $Path -PathType Leaf) -and
        (Get-Item -LiteralPath $Path).Length -gt 0
    ) "Screenshot capture did not create a nonempty PNG: $Path"
}

function Invoke-ShellCase {
    param(
        [Parameter(Mandatory = $true)] [string]$Executable,
        [Parameter(Mandatory = $true)] [string]$Arguments,
        [Parameter(Mandatory = $true)] [string]$Label,
        [Parameter(Mandatory = $true)] [int]$LogicalWidth,
        [Parameter(Mandatory = $true)] [int]$LogicalHeight,
        [Parameter(Mandatory = $true)] [bool]$ExpectSliderOnscreen,
        [Parameter(Mandatory = $true)] [pscustomobject]$InitialDestination,
        [double]$ExpectedSidebarWidth = [double]::NaN,
        [Parameter(Mandatory = $true)]
        [AllowEmptyCollection()]
        [Collections.Generic.List[Diagnostics.Process]]$Processes,
        [string]$ScreenshotDirectory = '',
        [string]$ExpectedKeyboardFocusAutomationId = '',
        [switch]$ExerciseDestinations,
        [switch]$ExerciseSidebar
    )

    $focusRecorderStarted = $false
    if (-not [String]::IsNullOrWhiteSpace(
        $ExpectedKeyboardFocusAutomationId
    )) {
        [OpaWinUiFocusRecorder]::Start()
        $focusRecorderStarted = $true
    }
    $process = New-AppProcess -Executable $Executable -Arguments $Arguments
    [void]$Processes.Add($process)
    try {
        $window = Wait-MainWindow $process
        Assert-Condition (
            [OpaWinUiShellNative]::Activate($window)
        ) "$Label could not foreground its Management Window."
        $frame = [OpaWinUiShellNative]::SetLogicalFrame(
            $window,
            $LogicalWidth,
            $LogicalHeight
        )
        $actualLogicalWidth = $frame[3] * 96.0 / $frame[0]
        $actualLogicalHeight = $frame[4] * 96.0 / $frame[0]
        Assert-Condition (
            [Math]::Abs($actualLogicalWidth - $LogicalWidth) -le 1.0 -and
            [Math]::Abs($actualLogicalHeight - $LogicalHeight) -le 1.0
        ) (
            "$Label client area was " +
            ('{0:F2}x{1:F2}' -f $actualLogicalWidth, $actualLogicalHeight) +
            " DIP; expected ${LogicalWidth}x${LogicalHeight} DIP."
        )
        $style = Assert-WindowChrome $window
        $snapshot = Wait-StableShell `
            -Window $window `
            -ExpectSliderOnscreen $ExpectSliderOnscreen `
            -ExpectedSelectedId $InitialDestination.AutomationId `
            -ExpectedHeading $InitialDestination.Heading `
            -ExpectedSidebarWidth $ExpectedSidebarWidth

        $initialKeyboardFocus = 'not-exercised'
        if (-not [String]::IsNullOrWhiteSpace(
            $ExpectedKeyboardFocusAutomationId
        )) {
            $initialKeyboardFocus = Wait-AutomationElementKeyboardFocus `
                -Window $window `
                -ProcessId $process.Id `
                -AutomationId $ExpectedKeyboardFocusAutomationId
        }

        $screenshotPath = ''
        if (-not [String]::IsNullOrWhiteSpace($ScreenshotDirectory)) {
            $screenshotPath = Join-Path $ScreenshotDirectory ($Label + '.png')
            Save-WindowScreenshot -Window $window -Path $screenshotPath
        }

        $navigationSequence = [Collections.Generic.List[string]]::new()
        $sidebarSequence = [Collections.Generic.List[string]]::new()
        $finalSelectedId = $snapshot.SelectedIds[0]
        $finalHeading = $snapshot.Heading
        $activeDestination = $InitialDestination
        $forcedCompactRestore = 'not-exercised'
        if ($ExerciseDestinations) {
            $pointerDestination = $destinations[1]
            $pointerPointSource = Select-DestinationWithPointer `
                -Window $window `
                -AutomationId $pointerDestination.AutomationId
            $snapshot = Wait-StableShell `
                -Window $window `
                -ExpectSliderOnscreen $ExpectSliderOnscreen `
                -ExpectedSelectedId $pointerDestination.AutomationId `
                -ExpectedHeading $pointerDestination.Heading
            [void]$navigationSequence.Add(
                'pointer-' + $pointerPointSource + ':' +
                $pointerDestination.AutomationId + ':' +
                (Format-CodePoints $snapshot.Heading)
            )
            $activeDestination = $pointerDestination

            $keyboardDestination = $destinations[2]
            Move-DestinationWithKeyboard `
                -Window $window `
                -CurrentAutomationId $pointerDestination.AutomationId `
                -Direction 'Down'
            $snapshot = Wait-StableShell `
                -Window $window `
                -ExpectSliderOnscreen $ExpectSliderOnscreen `
                -ExpectedSelectedId $keyboardDestination.AutomationId `
                -ExpectedHeading $keyboardDestination.Heading
            [void]$navigationSequence.Add(
                'keyboard-down-from-' + $pointerDestination.AutomationId + ':' +
                $keyboardDestination.AutomationId + ':' +
                (Format-CodePoints $snapshot.Heading)
            )
            $activeDestination = $keyboardDestination

            foreach ($destination in $destinations) {
                Select-DestinationWithUia `
                    -Window $window `
                    -AutomationId $destination.AutomationId
                $snapshot = Wait-StableShell `
                    -Window $window `
                    -ExpectSliderOnscreen $ExpectSliderOnscreen `
                    -ExpectedSelectedId $destination.AutomationId `
                    -ExpectedHeading $destination.Heading
                [void]$navigationSequence.Add(
                    'uia:' + $destination.AutomationId + ':' +
                    (Format-CodePoints $snapshot.Heading)
                )
                $activeDestination = $destination
            }
            $finalSelectedId = $snapshot.SelectedIds[0]
            $finalHeading = $snapshot.Heading
        }

        if ($ExerciseSidebar) {
            Assert-Condition (
                $ExpectSliderOnscreen -and $snapshot.SliderRangeSupported
            ) 'Sidebar interactions require an onscreen RangeValue Slider.'

            $pointerInitialWidth = $snapshot.SliderValue
            $pointerTargetWidth = if ($pointerInitialWidth -lt 250.0) {
                272.0
            }
            else {
                224.0
            }
            Set-SidebarWidthWithPointer `
                -Window $window `
                -TargetWidth $pointerTargetWidth
            $snapshot = Wait-StableShell `
                -Window $window `
                -ExpectSliderOnscreen $true `
                -ExpectedSelectedId $activeDestination.AutomationId `
                -ExpectedHeading $activeDestination.Heading
            Assert-Condition (
                [Math]::Abs(
                    $snapshot.SliderValue - $pointerInitialWidth
                ) -ge 4.0 -and
                [Math]::Abs(
                    $snapshot.SliderValue - $pointerTargetWidth
                ) -le 18.0
            ) (
                'Pointer input did not move SidebarWidthSlider near its target; ' +
                "initial=$pointerInitialWidth, target=$pointerTargetWidth, " +
                "actual=$($snapshot.SliderValue)."
            )
            [void]$sidebarSequence.Add(
                "pointer:$pointerInitialWidth->$($snapshot.SliderValue)"
            )

            Set-SidebarWidthWithUia -Window $window -Value 240.0
            $snapshot = Wait-StableShell `
                -Window $window `
                -ExpectSliderOnscreen $true `
                -ExpectedSelectedId $activeDestination.AutomationId `
                -ExpectedHeading $activeDestination.Heading `
                -ExpectedSidebarWidth 240.0
            [void]$sidebarSequence.Add('uia-range-value:240')

            Adjust-SidebarWidthWithKeyboard `
                -Window $window `
                -Direction 'Right'
            $snapshot = Wait-StableShell `
                -Window $window `
                -ExpectSliderOnscreen $true `
                -ExpectedSelectedId $activeDestination.AutomationId `
                -ExpectedHeading $activeDestination.Heading `
                -ExpectedSidebarWidth $sidebarPersistenceWidth
            [void]$sidebarSequence.Add(
                "keyboard-right:$($snapshot.SliderValue)"
            )

            $paneToggle = Get-PaneToggleButton $window
            $togglePointSource = Invoke-AutomationElementWithPointer `
                -Window $window `
                -Element $paneToggle `
                -Label 'AppTitleBar pane toggle'
            $snapshot = Wait-StableShell `
                -Window $window `
                -ExpectSliderOnscreen $false `
                -ExpectedSelectedId $activeDestination.AutomationId `
                -ExpectedHeading $activeDestination.Heading
            [void]$sidebarSequence.Add(
                "toggle-pointer-${togglePointSource}:compact"
            )

            Invoke-PaneToggleWithKeyboard -Window $window
            $snapshot = Wait-StableShell `
                -Window $window `
                -ExpectSliderOnscreen $true `
                -ExpectedSelectedId $activeDestination.AutomationId `
                -ExpectedHeading $activeDestination.Heading `
                -ExpectedSidebarWidth $sidebarPersistenceWidth
            [void]$sidebarSequence.Add('toggle-keyboard-space:expanded')

            Invoke-PaneToggleWithUia -Window $window
            $snapshot = Wait-StableShell `
                -Window $window `
                -ExpectSliderOnscreen $false `
                -ExpectedSelectedId $activeDestination.AutomationId `
                -ExpectedHeading $activeDestination.Heading
            Invoke-PaneToggleWithUia -Window $window
            $snapshot = Wait-StableShell `
                -Window $window `
                -ExpectSliderOnscreen $true `
                -ExpectedSelectedId $activeDestination.AutomationId `
                -ExpectedHeading $activeDestination.Heading `
                -ExpectedSidebarWidth $sidebarPersistenceWidth
            [void]$sidebarSequence.Add('toggle-uia-invoke:compact->expanded')

            [void][OpaWinUiShellNative]::SetLogicalFrame($window, 640, 480)
            $snapshot = Wait-StableShell `
                -Window $window `
                -ExpectSliderOnscreen $false `
                -ExpectedSelectedId $activeDestination.AutomationId `
                -ExpectedHeading $activeDestination.Heading
            [void][OpaWinUiShellNative]::SetLogicalFrame(
                $window,
                $LogicalWidth,
                $LogicalHeight
            )
            $snapshot = Wait-StableShell `
                -Window $window `
                -ExpectSliderOnscreen $true `
                -ExpectedSelectedId $activeDestination.AutomationId `
                -ExpectedHeading $activeDestination.Heading `
                -ExpectedSidebarWidth $sidebarPersistenceWidth
            $forcedCompactRestore = 'PASS'
            [void]$sidebarSequence.Add(
                "forced-compact-640:restore-$($snapshot.SliderValue)"
            )
            $finalSelectedId = $snapshot.SelectedIds[0]
            $finalHeading = $snapshot.Heading
        }

        Invoke-CloseChoiceExit `
            -Process $process `
            -Window $window `
            -Label $Label

        return [pscustomobject]@{
            Case = $Label
            Arguments = $Arguments
            LogicalWidth = $LogicalWidth
            LogicalHeight = $LogicalHeight
            Dpi = $frame[0]
            PhysicalWidth = $frame[1]
            PhysicalHeight = $frame[2]
            ActualPhysicalWidth = $frame[3]
            ActualPhysicalHeight = $frame[4]
            ActualLogicalWidth = '{0:F2}' -f $actualLogicalWidth
            ActualLogicalHeight = '{0:F2}' -f $actualLogicalHeight
            OuterPhysicalWidth = $frame[5]
            OuterPhysicalHeight = $frame[6]
            Sidebar = if ($ExpectSliderOnscreen) { 'expanded' } else { 'compact' }
            SidebarWidth = if ($snapshot.SliderOnscreen) {
                $snapshot.SliderValue
            }
            else {
                ''
            }
            SidebarRange = if ($snapshot.SliderRangeSupported) {
                "$($snapshot.SliderMinimum)..$($snapshot.SliderMaximum)"
            }
            else {
                'collapsed'
            }
            RangeValuePattern = if ($snapshot.SliderRangeSupported) {
                'present-writable'
            }
            else {
                'collapsed'
            }
            ExpectedSidebarWidth = if ([double]::IsNaN($ExpectedSidebarWidth)) {
                ''
            }
            else {
                $ExpectedSidebarWidth
            }
            RestartPersistence = if ($Label -eq 'gui-restart-960x680') {
                'PASS'
            }
            else {
                'not-exercised'
            }
            InitialSelected = $InitialDestination.AutomationId
            InitialKeyboardFocus = $initialKeyboardFocus
            FinalSelected = $finalSelectedId
            FinalHeading = Format-CodePoints $finalHeading
            NavigationSequence = @($navigationSequence) -join '|'
            SidebarSequence = @($sidebarSequence) -join '|'
            ForcedCompactRestore = $forcedCompactRestore
            WindowStyle = $style
            SystemMenu = 'present'
            NativeCaptionAutomation = 'NOT_AUTOMATED'
            SnapLayoutAutomation = 'NOT_AUTOMATED'
            CloseChoice = 'exit'
            Screenshot = $screenshotPath
            Result = 'PASS'
        }
    }
    catch {
        if (-not [String]::IsNullOrWhiteSpace($ScreenshotDirectory) -and
            $window -ne [IntPtr]::Zero -and
            [OpaWinUiShellNative]::IsWindow($window)) {
            $failureScreenshotPath = Join-Path `
                $ScreenshotDirectory `
                ($Label + '-failure.png')
            try {
                Save-WindowScreenshot `
                    -Window $window `
                    -Path $failureScreenshotPath
            }
            catch {
                Write-Warning (
                    "Could not capture ${Label} failure screenshot: " +
                    $_.Exception.Message
                )
            }
        }
        throw
    }
    finally {
        if ($focusRecorderStarted) {
            [OpaWinUiFocusRecorder]::Stop()
        }
        Stop-TestProcess $process
    }
}

function Write-Evidence {
    param(
        [Parameter(Mandatory = $true)] [string]$Directory,
        [Parameter(Mandatory = $true)]
        [AllowEmptyCollection()]
        [object[]]$Results,
        [Parameter(Mandatory = $true)] [string]$SourceRoot,
        [Parameter(Mandatory = $true)] [string]$Status,
        [string]$Failure = ''
    )

    [IO.Directory]::CreateDirectory($Directory) | Out-Null
    $encoding = [Text.UTF8Encoding]::new($false)
    $tsvPath = Join-Path $Directory 'windows-winui-shell-smoke.tsv'
    [string[]]$tsv = @(
        $Results | ConvertTo-Csv -NoTypeInformation -Delimiter "`t"
    )
    [IO.File]::WriteAllLines($tsvPath, $tsv, $encoding)

    $versionKey = Get-ItemProperty -LiteralPath (
        'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion'
    )
    $summary = @(
        "Status: $Status"
        "TimestampUtc: $([DateTime]::UtcNow.ToString('o'))"
        "DisplayVersion: $($versionKey.DisplayVersion)"
        "CurrentBuild: $($versionKey.CurrentBuild)"
        "UBR: $($versionKey.UBR)"
        "SourceStaging: $SourceRoot"
        "CasesCompleted: $($Results.Count)"
        'NativeCaptionAutomation: NOT_AUTOMATED; native style and system-menu prerequisites only'
        'SnapLayoutAutomation: NOT_AUTOMATED; requires manual Windows shell verification'
    )
    if (-not [String]::IsNullOrWhiteSpace($Failure)) {
        $summary += "Failure: $Failure"
    }
    [IO.File]::WriteAllLines(
        (Join-Path $Directory 'windows-winui-shell-smoke.txt'),
        $summary,
        $encoding
    )
}

$sourceRoot = (Resolve-Path -LiteralPath $StagingPath).Path
Assert-Condition (
    Test-Path -LiteralPath $sourceRoot -PathType Container
) "The staging directory was not found: $sourceRoot"
$sourceExecutable = Join-Path $sourceRoot 'VaultAutoUnlock.exe'
Assert-Condition (
    Test-Path -LiteralPath $sourceExecutable -PathType Leaf
) "The staged executable was not found: $sourceExecutable"

$runtimeDataFiles = @(
    Get-ChildItem -LiteralPath $sourceRoot -Recurse -Force -File |
        Where-Object {
            $_.Name -ieq 'settings.ini' -or $_.Name -ieq 'last-status.txt'
        }
)
if ($runtimeDataFiles.Count -ne 0) {
    $relativeNames = @($runtimeDataFiles | ForEach-Object { $_.FullName }) -join ', '
    throw "Refusing to smoke a staging tree containing runtime data: $relativeNames"
}

$localAppData = [Environment]::GetFolderPath('LocalApplicationData')
Assert-Condition (
    -not [String]::IsNullOrWhiteSpace($localAppData)
) 'LOCALAPPDATA is required for disposable WinUI shell smoke files.'
$smokeRoot = Join-Path $localAppData 'VaultAutoUnlockDev\smoke'
$runtimeRoot = Join-Path $smokeRoot (
    'winui-shell-' + [Guid]::NewGuid().ToString('N')
)
Assert-ChildPath $runtimeRoot $smokeRoot
Assert-Condition (
    -not (Test-SameOrChildPath $runtimeRoot $sourceRoot)
) 'The disposable smoke path must not be inside the source staging tree.'
Assert-Condition (
    -not (Test-SameOrChildPath $sourceRoot $runtimeRoot)
) 'The source staging tree must not be inside the disposable smoke path.'

$resolvedEvidenceDirectory = ''
if (-not [String]::IsNullOrWhiteSpace($EvidenceDirectory)) {
    $resolvedEvidenceDirectory = Get-FullPath $EvidenceDirectory
    Assert-Condition (
        -not (Test-SameOrChildPath $resolvedEvidenceDirectory $sourceRoot)
    ) 'EvidenceDirectory must not be inside the source staging tree.'
    Assert-Condition (
        -not (Test-SameOrChildPath $resolvedEvidenceDirectory $runtimeRoot)
    ) 'EvidenceDirectory must not be inside the disposable smoke tree.'
    [IO.Directory]::CreateDirectory($resolvedEvidenceDirectory) | Out-Null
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
        throw "Could not create the disposable smoke copy: robocopy $copyExitCode"
    }

    $sourceManifest = @(Get-TreeManifest $sourceRoot)
    $runtimeManifest = @(Get-TreeManifest $runtimeRoot)
    $manifestDifference = @(
        Compare-Object `
            -ReferenceObject $sourceManifest `
            -DifferenceObject $runtimeManifest
    )
    Assert-Condition (
        $manifestDifference.Count -eq 0
    ) 'The disposable smoke tree differs from the complete staging tree.'

    $executable = Join-Path $runtimeRoot 'VaultAutoUnlock.exe'
    Assert-Condition (
        (Get-FileHash -LiteralPath $executable -Algorithm SHA256).Hash -eq
        (Get-FileHash -LiteralPath $sourceExecutable -Algorithm SHA256).Hash
    ) 'The disposable executable differs from the staged executable.'

    if ($Scenario -eq 'All') {
        $frames = @(
            [pscustomobject]@{ Width = 640; Height = 480; Expanded = $false },
            [pscustomobject]@{ Width = 800; Height = 560; Expanded = $true },
            [pscustomobject]@{ Width = 960; Height = 680; Expanded = $true },
            [pscustomobject]@{ Width = 1120; Height = 720; Expanded = $true },
            [pscustomobject]@{ Width = 1440; Height = 900; Expanded = $true }
        )
        foreach ($frame in $frames) {
            $exerciseDestinations = $frame.Width -eq 960
            $exerciseSidebar = $frame.Width -eq 960
            $expectedPersistedWidth = if ($frame.Width -gt 960) {
                $sidebarPersistenceWidth
            }
            else {
                [double]::NaN
            }
            $label = "gui-$($frame.Width)x$($frame.Height)"
            [void]$results.Add((Invoke-ShellCase `
                -Executable $executable `
                -Arguments 'gui' `
                -Label $label `
                -LogicalWidth $frame.Width `
                -LogicalHeight $frame.Height `
                -ExpectSliderOnscreen $frame.Expanded `
                -InitialDestination $destinations[0] `
                -ExpectedSidebarWidth $expectedPersistedWidth `
                -Processes $processes `
                -ScreenshotDirectory $resolvedEvidenceDirectory `
                -ExerciseDestinations:$exerciseDestinations `
                -ExerciseSidebar:$exerciseSidebar))

            if ($exerciseSidebar) {
                [void]$results.Add((Invoke-ShellCase `
                    -Executable $executable `
                    -Arguments 'gui' `
                    -Label 'gui-restart-960x680' `
                    -LogicalWidth 960 `
                    -LogicalHeight 680 `
                    -ExpectSliderOnscreen $true `
                    -InitialDestination $destinations[0] `
                    -ExpectedSidebarWidth $sidebarPersistenceWidth `
                    -Processes $processes `
                    -ScreenshotDirectory $resolvedEvidenceDirectory))
            }
        }
    }

    $setupExpectedSidebarWidth = if ($Scenario -eq 'All') {
        $sidebarPersistenceWidth
    }
    else {
        [double]::NaN
    }
    [void]$results.Add((Invoke-ShellCase `
        -Executable $executable `
        -Arguments 'setup' `
        -Label 'setup-960x680' `
        -LogicalWidth 960 `
        -LogicalHeight 680 `
        -ExpectSliderOnscreen $true `
        -InitialDestination $destinations[1] `
        -ExpectedKeyboardFocusAutomationId 'PasswordInput' `
        -ExpectedSidebarWidth $setupExpectedSidebarWidth `
        -Processes $processes `
        -ScreenshotDirectory $resolvedEvidenceDirectory))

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
            [void]$failureMessages.Add(
                "Process disposal: $($_.Exception.Message)"
            )
        }
    }
}

try {
    Assert-ChildPath $runtimeRoot $smokeRoot
    if (Test-Path -LiteralPath $runtimeRoot) {
        Remove-Item -LiteralPath $runtimeRoot -Recurse -Force
    }
    if (Test-Path -LiteralPath $runtimeRoot) {
        throw "Disposable smoke tree still exists: $runtimeRoot"
    }
}
catch {
    [void]$failureMessages.Add("Filesystem cleanup: $($_.Exception.Message)")
}

if (-not [String]::IsNullOrWhiteSpace($resolvedEvidenceDirectory)) {
    $evidenceStatus = if ($failureMessages.Count -eq 0) { 'PASS' } else { 'FAIL' }
    $evidenceFailure = @($failureMessages) -join ' | '
    try {
        Write-Evidence `
            -Directory $resolvedEvidenceDirectory `
            -Results @($results) `
            -SourceRoot $sourceRoot `
            -Status $evidenceStatus `
            -Failure $evidenceFailure
    }
    catch {
        [void]$failureMessages.Add(
            "Evidence write: $($_.Exception.Message)"
        )
        try {
            Write-Evidence `
                -Directory $resolvedEvidenceDirectory `
                -Results @($results) `
                -SourceRoot $sourceRoot `
                -Status 'FAIL' `
                -Failure (@($failureMessages) -join ' | ')
        }
        catch {
            Write-Warning "Could not overwrite failure evidence: $($_.Exception.Message)"
        }
    }
}

if ($failureMessages.Count -ne 0) {
    throw (@($failureMessages) -join ' | ')
}

$results | Format-Table -AutoSize
Write-Output 'Windows WinUI shell smoke passed.'
