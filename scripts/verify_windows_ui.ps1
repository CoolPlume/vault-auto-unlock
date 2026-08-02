param(
    [Parameter(Mandatory = $true)]
    [string]$ExecutablePath,

    [Parameter(Mandatory = $true)]
    [string]$ProbePath,

    [string]$EvidenceDirectory =
        ".scratch\liquid-glass-ui\evidence\revision\windows",

    [switch]$ForceSolid,

    [switch]$ForceRendererFallback
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest

$nativeSource = @"
using System;
using System.Runtime.InteropServices;
using System.Text;

public static class OpaWindowsUiNative
{
    public delegate bool EnumWindowsProc(IntPtr window, IntPtr parameter);

    [StructLayout(LayoutKind.Sequential)]
    public struct Rect
    {
        public int Left;
        public int Top;
        public int Right;
        public int Bottom;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct ScrollInfo
    {
        public uint Size;
        public uint Mask;
        public int Minimum;
        public int Maximum;
        public uint Page;
        public int Position;
        public int TrackPosition;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct Point
    {
        public int X;
        public int Y;
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct TitleBarInfo
    {
        public uint Size;
        public Rect Bounds;

        [MarshalAs(UnmanagedType.ByValArray, SizeConst = 6)]
        public uint[] State;
    }

    [DllImport("user32.dll")]
    public static extern bool SetProcessDpiAwarenessContext(IntPtr value);

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern IntPtr FindWindow(string className, string windowName);

    [DllImport("user32.dll")]
    public static extern uint GetDpiForWindow(IntPtr window);

    [DllImport("user32.dll")]
    public static extern bool GetClientRect(IntPtr window, out Rect rectangle);

    [DllImport("user32.dll")]
    public static extern bool GetWindowRect(IntPtr window, out Rect rectangle);

    [DllImport("user32.dll")]
    public static extern bool GetTitleBarInfo(
        IntPtr window,
        ref TitleBarInfo information);

    [DllImport("user32.dll")]
    public static extern bool IsWindowVisible(IntPtr window);

    [DllImport("user32.dll")]
    public static extern bool IsWindow(IntPtr window);

    [DllImport("user32.dll")]
    public static extern IntPtr GetWindow(IntPtr window, uint command);

    [DllImport("user32.dll")]
    public static extern uint GetWindowThreadProcessId(
        IntPtr window,
        out uint processId);

    [DllImport("user32.dll")]
    public static extern bool ClientToScreen(IntPtr window, ref Point point);

    [DllImport("user32.dll")]
    public static extern IntPtr GetParent(IntPtr window);

    [DllImport("user32.dll")]
    public static extern int GetDlgCtrlID(IntPtr window);

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern int GetClassName(
        IntPtr window,
        StringBuilder className,
        int maximumCount);

    [DllImport("user32.dll", EntryPoint = "GetWindowLongPtrW")]
    public static extern IntPtr GetWindowLongPtr(IntPtr window, int index);

    [DllImport("user32.dll")]
    public static extern bool AdjustWindowRectExForDpi(
        ref Rect rectangle,
        uint style,
        bool hasMenu,
        uint extendedStyle,
        uint dpi);

    [DllImport("user32.dll")]
    public static extern bool SetWindowPos(
        IntPtr window,
        IntPtr insertAfter,
        int x,
        int y,
        int width,
        int height,
        uint flags);

    [DllImport("user32.dll")]
    public static extern bool SetForegroundWindow(IntPtr window);

    [DllImport("user32.dll")]
    public static extern bool EnumChildWindows(
        IntPtr parent,
        EnumWindowsProc callback,
        IntPtr parameter);

    [DllImport("user32.dll")]
    public static extern IntPtr SendMessage(
        IntPtr window,
        uint message,
        IntPtr wordParameter,
        IntPtr longParameter);

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern IntPtr SendMessage(
        IntPtr window,
        uint message,
        IntPtr wordParameter,
        string longParameter);

    [DllImport("user32.dll")]
    public static extern bool GetScrollInfo(
        IntPtr window,
        int bar,
        ref ScrollInfo information);

    [DllImport("dwmapi.dll")]
    public static extern int DwmGetWindowAttribute(
        IntPtr window,
        int attribute,
        out int value,
        int valueSize);
}
"@

Add-Type -TypeDefinition $nativeSource
[void][OpaWindowsUiNative]::SetProcessDpiAwarenessContext([IntPtr](-4))
Add-Type -AssemblyName System.Drawing
Add-Type -AssemblyName System.Windows.Forms

$sourceExecutable = (Resolve-Path -LiteralPath $ExecutablePath).Path
$probe = (Resolve-Path -LiteralPath $ProbePath).Path
$evidence = [IO.Path]::GetFullPath((Join-Path (Get-Location) $EvidenceDirectory))
[IO.Directory]::CreateDirectory($evidence) | Out-Null
$sourceSettings = Join-Path (
    [IO.Path]::GetDirectoryName($sourceExecutable)
) "settings.ini"
if (Test-Path -LiteralPath $sourceSettings) {
    throw (
        "Refusing to launch an executable beside a pre-existing settings.ini: " +
        $sourceSettings
    )
}

$runtimeRoot = Join-Path ([IO.Path]::GetTempPath()) (
    "opa-windows-ui-verification-" + [Guid]::NewGuid().ToString("N")
)
[IO.Directory]::CreateDirectory($runtimeRoot) | Out-Null
$executable = Join-Path $runtimeRoot "VaultAutoUnlock.exe"
$runtimeSettings = Join-Path $runtimeRoot "settings.ini"
Copy-Item -LiteralPath $sourceExecutable -Destination $executable
$fixture = @"
[Startup]
LoginUnlock=false
ResidentStartup=false
DelaySeconds=20
TimeoutSeconds=90

[Window]
ClosePreference=ask
SidebarForm=expanded
SidebarExpandedWidth=240
"@
[IO.File]::WriteAllText(
    $runtimeSettings,
    $fixture,
    [Text.UTF8Encoding]::new($false)
)

$windowClass = "VaultAutoUnlock.ManagementWindow.v1"
$wmCommand = 0x0111
$wmSetText = 0x000c
$wmVerticalScroll = 0x0115
$scrollBottom = 7
$scrollBarVertical = 1
$scrollInfoAll = 0x17
$windowStyleIndex = -16
$extendedStyleIndex = -20
$windowExControlParent = 0x00010000L
$windowExTopmost = 0x00000008L
$windowVerticalScroll = 0x00200000L
$noActivateOrZOrder = 0x0014
$windowTopmost = [IntPtr](-1)
$windowNotTopmost = [IntPtr](-2)
$getWindowNext = 2
$getWindowPrevious = 3
$captureBackdropPositionFlags = 0x0050
$captureTargetPositionFlags = 0x0053
$dwmSystemBackdropAttribute = 38
$dwmBackdropNone = 1
$dwmBackdropMainWindow = 2
$navigationOverview = 122
$navigationAutomaticUnlock = 123
$passwordControl = 106
$passwordConfirmationControl = 107
$discardDraftControl = 127
$pageHostControl = 129
$sidebarToggleControl = 130
$sidebarDividerControl = 131
$windowCaption = 0x00c00000L
$windowSystemMenu = 0x00080000L
$windowThickFrame = 0x00040000L
$windowMinimizeBox = 0x00020000L
$windowMaximizeBox = 0x00010000L
$compactSidebarWidth = 64
$fixtureExpandedWidth = 240
$rangeValueTestWidth = 248

$frames = @(
    [pscustomobject]@{ Width = 640; Height = 480 },
    [pscustomobject]@{ Width = 800; Height = 560 },
    [pscustomobject]@{ Width = 960; Height = 680 },
    [pscustomobject]@{ Width = 1120; Height = 720 },
    [pscustomobject]@{ Width = 1440; Height = 900 }
)

function Get-WindowClassName {
    param([IntPtr]$Window)

    $builder = [Text.StringBuilder]::new(256)
    [void][OpaWindowsUiNative]::GetClassName($Window, $builder, $builder.Capacity)
    return $builder.ToString()
}

function Get-DescendantWindows {
    param([IntPtr]$Window)

    $result = [Collections.Generic.List[IntPtr]]::new()
    $callback = [OpaWindowsUiNative+EnumWindowsProc]{
        param([IntPtr]$child, [IntPtr]$parameter)
        $result.Add($child)
        return $true
    }
    [void][OpaWindowsUiNative]::EnumChildWindows($Window, $callback, [IntPtr]::Zero)
    return $result.ToArray()
}

function Get-ControlById {
    param(
        [IntPtr[]]$Descendants,
        [int]$Id
    )

    foreach ($window in $Descendants) {
        if ([OpaWindowsUiNative]::GetDlgCtrlID($window) -eq $Id) {
            return $window
        }
    }
    return [IntPtr]::Zero
}

function Get-PageHost {
    param(
        [IntPtr]$Root,
        [IntPtr[]]$Descendants
    )

    foreach ($window in $Descendants) {
        if ([OpaWindowsUiNative]::GetDlgCtrlID($window) -eq $pageHostControl) {
            return $window
        }
        if ([OpaWindowsUiNative]::GetParent($window) -ne $Root) {
            continue
        }
        if ((Get-WindowClassName -Window $window) -ne "Static") {
            continue
        }
        $style = [OpaWindowsUiNative]::GetWindowLongPtr(
            $window,
            $windowStyleIndex
        ).ToInt64()
        $extendedStyle = [OpaWindowsUiNative]::GetWindowLongPtr(
            $window,
            $extendedStyleIndex
        ).ToInt64()
        if (($style -band $windowVerticalScroll) -ne 0 -and
            ($extendedStyle -band $windowExControlParent) -ne 0) {
            return $window
        }
    }
    return [IntPtr]::Zero
}

function Get-SidebarSnapshot {
    param(
        [IntPtr]$Root,
        [uint32]$Dpi
    )

    $descendants = Get-DescendantWindows -Window $Root
    $pageHost = Get-PageHost -Root $Root -Descendants $descendants
    if ($pageHost -eq [IntPtr]::Zero) {
        throw "The page host was not found while measuring the Sidebar."
    }
    $divider = Get-ControlById `
        -Descendants $descendants `
        -Id $sidebarDividerControl
    if ($divider -eq [IntPtr]::Zero) {
        throw "The native Sidebar Divider HWND was not found."
    }
    $hostBounds = [OpaWindowsUiNative+Rect]::new()
    if (-not [OpaWindowsUiNative]::GetWindowRect(
        $pageHost,
        [ref]$hostBounds
    )) {
        throw "GetWindowRect failed for the page host."
    }
    $clientOrigin = [OpaWindowsUiNative+Point]::new()
    if (-not [OpaWindowsUiNative]::ClientToScreen(
        $Root,
        [ref]$clientOrigin
    )) {
        throw "ClientToScreen failed for the Management Window."
    }
    return [pscustomobject]@{
        Width = [Math]::Round(
            ($hostBounds.Left - $clientOrigin.X) * 96.0 / $Dpi
        )
        DividerVisible = [OpaWindowsUiNative]::IsWindowVisible($divider)
    }
}

function Test-NativeCaption {
    param([IntPtr]$Window)

    $windowBounds = [OpaWindowsUiNative+Rect]::new()
    $clientBounds = [OpaWindowsUiNative+Rect]::new()
    $clientOrigin = [OpaWindowsUiNative+Point]::new()
    $titleBar = [OpaWindowsUiNative+TitleBarInfo]::new()
    $titleBar.Size = [Runtime.InteropServices.Marshal]::SizeOf(
        [type][OpaWindowsUiNative+TitleBarInfo]
    )
    $titleBar.State = [uint32[]]::new(6)
    $boundsValid =
        [OpaWindowsUiNative]::GetWindowRect($Window, [ref]$windowBounds) -and
        [OpaWindowsUiNative]::GetClientRect($Window, [ref]$clientBounds) -and
        [OpaWindowsUiNative]::ClientToScreen($Window, [ref]$clientOrigin) -and
        [OpaWindowsUiNative]::GetTitleBarInfo($Window, [ref]$titleBar)
    $style = [OpaWindowsUiNative]::GetWindowLongPtr(
        $Window,
        $windowStyleIndex
    ).ToInt64()
    $requiredStyle =
        $windowCaption -bor $windowSystemMenu -bor $windowThickFrame -bor
        $windowMinimizeBox -bor $windowMaximizeBox
    $styleValid = ($style -band $requiredStyle) -eq $requiredStyle
    $geometryValid =
        $boundsValid -and
        $clientOrigin.Y -gt $windowBounds.Top -and
        $titleBar.Bounds.Right -gt $titleBar.Bounds.Left -and
        $titleBar.Bounds.Bottom -gt $titleBar.Bounds.Top -and
        $titleBar.Bounds.Left -ge ($windowBounds.Left - 2) -and
        $titleBar.Bounds.Right -le ($windowBounds.Right + 2) -and
        $titleBar.Bounds.Top -ge ($windowBounds.Top - 2) -and
        $titleBar.Bounds.Bottom -le ($clientOrigin.Y + 2)
    return [pscustomobject]@{
        Valid = $styleValid -and $geometryValid
        Height = $clientOrigin.Y - $windowBounds.Top
        StyleValid = $styleValid
        GeometryValid = $geometryValid
    }
}

function Test-ImageContent {
    param([string]$Path)

    $bitmap = [Drawing.Bitmap]::new($Path)
    try {
        $colors = [Collections.Generic.HashSet[int]]::new()
        $stepX = [Math]::Max(1, [Math]::Floor($bitmap.Width / 12))
        $stepY = [Math]::Max(1, [Math]::Floor($bitmap.Height / 12))
        for ($x = 0; $x -lt $bitmap.Width; $x += $stepX) {
            for ($y = 0; $y -lt $bitmap.Height; $y += $stepY) {
                [void]$colors.Add($bitmap.GetPixel($x, $y).ToArgb())
            }
        }
        return $colors.Count -ge 3
    }
    finally {
        $bitmap.Dispose()
    }
}

function Invoke-UiaProbe {
    param(
        [IntPtr]$Root,
        [int]$ProcessId,
        [int]$SelectedControlId,
        [bool]$ExpectEffectiveCompact,
        [bool]$ExpectPreferenceCompact,
        [Nullable[int]]$SetDividerValue
    )

    $arguments = @(
        "--hwnd", $Root.ToInt64().ToString(),
        "--pid", $ProcessId.ToString(),
        "--selected-control-id", $SelectedControlId.ToString(),
        "--expect-effective-compact", $(
            if ($ExpectEffectiveCompact) { "1" } else { "0" }
        ),
        "--expect-preference-compact", $(
            if ($ExpectPreferenceCompact) { "1" } else { "0" }
        )
    )
    if ($null -ne $SetDividerValue) {
        $arguments += @(
            "--set-divider-value",
            $SetDividerValue.ToString()
        )
    }
    $output = & $probe @arguments 2>&1
    return [pscustomobject]@{
        ExitCode = $LASTEXITCODE
        Output = $output
    }
}

function Set-LogicalClientSize {
    param(
        [IntPtr]$Window,
        [int]$Width,
        [int]$Height
    )

    $dpi = [OpaWindowsUiNative]::GetDpiForWindow($Window)
    $rectangle = [OpaWindowsUiNative+Rect]::new()
    $rectangle.Right = [Math]::Round($Width * $dpi / 96.0)
    $rectangle.Bottom = [Math]::Round($Height * $dpi / 96.0)
    $styleValue = [OpaWindowsUiNative]::GetWindowLongPtr(
        $Window,
        $windowStyleIndex
    ).ToInt64()
    $extendedStyleValue = [OpaWindowsUiNative]::GetWindowLongPtr(
        $Window,
        $extendedStyleIndex
    ).ToInt64()
    $style = [Convert]::ToUInt32($styleValue -band 0xffffffffL)
    $extendedStyle = [Convert]::ToUInt32($extendedStyleValue -band 0xffffffffL)
    if (-not [OpaWindowsUiNative]::AdjustWindowRectExForDpi(
        [ref]$rectangle,
        $style,
        $false,
        $extendedStyle,
        $dpi
    )) {
        throw "AdjustWindowRectExForDpi failed."
    }
    if (-not [OpaWindowsUiNative]::SetWindowPos(
        $Window,
        [IntPtr]::Zero,
        32,
        32,
        $rectangle.Right - $rectangle.Left,
        $rectangle.Bottom - $rectangle.Top,
        $noActivateOrZOrder
    )) {
        throw "SetWindowPos failed."
    }
    Start-Sleep -Milliseconds 250
}

function Get-ScrollPosition {
    param([IntPtr]$Window)

    $information = [OpaWindowsUiNative+ScrollInfo]::new()
    $information.Size = [Runtime.InteropServices.Marshal]::SizeOf(
        [type][OpaWindowsUiNative+ScrollInfo]
    )
    $information.Mask = $scrollInfoAll
    if (-not [OpaWindowsUiNative]::GetScrollInfo(
        $Window,
        $scrollBarVertical,
        [ref]$information
    )) {
        throw "GetScrollInfo failed."
    }
    return $information.Position
}

function Invoke-Navigation {
    param(
        [IntPtr]$Root,
        [IntPtr[]]$Descendants,
        [int]$Id
    )

    $button = Get-ControlById -Descendants $Descendants -Id $Id
    if ($button -eq [IntPtr]::Zero) {
        throw "Navigation control $Id was not found."
    }
    [void][OpaWindowsUiNative]::SendMessage(
        $Root,
        $wmCommand,
        [IntPtr]$Id,
        $button
    )
    Start-Sleep -Milliseconds 150
}

function Test-RectanglesIntersect {
    param(
        [OpaWindowsUiNative+Rect]$First,
        [OpaWindowsUiNative+Rect]$Second
    )

    return $First.Left -lt $Second.Right -and
        $First.Right -gt $Second.Left -and
        $First.Top -lt $Second.Bottom -and
        $First.Bottom -gt $Second.Top
}

function Assert-CaptureTargetIdentity {
    param(
        [IntPtr]$Window,
        [int]$ExpectedProcessId
    )

    if ($Window -eq [IntPtr]::Zero -or
        -not [OpaWindowsUiNative]::IsWindow($Window)) {
        throw "The capture target HWND is invalid."
    }
    $ownerProcessId = [uint32]0
    if ([OpaWindowsUiNative]::GetWindowThreadProcessId(
        $Window,
        [ref]$ownerProcessId
    ) -eq 0 -or $ownerProcessId -ne [uint32]$ExpectedProcessId) {
        throw (
            "Capture target HWND $($Window.ToInt64()) belongs to PID " +
            "$ownerProcessId; expected $ExpectedProcessId."
        )
    }
    $actualClassName = Get-WindowClassName -Window $Window
    if ($actualClassName -ne $windowClass) {
        throw (
            "Capture target HWND $($Window.ToInt64()) has class " +
            "'$actualClassName'; expected '$windowClass'."
        )
    }
}

function Assert-CaptureIsolation {
    param(
        [IntPtr]$Window,
        [IntPtr]$Backdrop,
        [int]$ExpectedProcessId,
        [OpaWindowsUiNative+Rect]$ExpectedBounds
    )

    Assert-CaptureTargetIdentity `
        -Window $Window `
        -ExpectedProcessId $ExpectedProcessId

    if ($Backdrop -eq [IntPtr]::Zero -or
        -not [OpaWindowsUiNative]::IsWindow($Backdrop)) {
        throw "The capture backdrop HWND is invalid."
    }
    $backdropProcessId = [uint32]0
    if ([OpaWindowsUiNative]::GetWindowThreadProcessId(
        $Backdrop,
        [ref]$backdropProcessId
    ) -eq 0 -or $backdropProcessId -ne [uint32]$PID) {
        throw "The capture backdrop is not owned by this verifier process."
    }

    $targetBounds = [OpaWindowsUiNative+Rect]::new()
    $backdropBounds = [OpaWindowsUiNative+Rect]::new()
    if (-not [OpaWindowsUiNative]::GetWindowRect(
        $Window,
        [ref]$targetBounds
    ) -or -not [OpaWindowsUiNative]::GetWindowRect(
        $Backdrop,
        [ref]$backdropBounds
    )) {
        throw "Capture isolation bounds could not be read."
    }
    foreach ($property in @("Left", "Top", "Right", "Bottom")) {
        if ($targetBounds.$property -ne $ExpectedBounds.$property -or
            $backdropBounds.$property -ne $ExpectedBounds.$property) {
            throw "Capture target or backdrop bounds changed unexpectedly."
        }
    }

    $windowBehindTarget = [OpaWindowsUiNative]::GetWindow(
        $Window,
        $getWindowNext
    )
    $windowsBehindVisited = 0
    while ($windowBehindTarget -ne [IntPtr]::Zero -and
        -not [OpaWindowsUiNative]::IsWindowVisible($windowBehindTarget)) {
        $windowsBehindVisited++
        if ($windowsBehindVisited -gt 4096) {
            throw "Capture backdrop validation exceeded its window limit."
        }
        $nextWindowBehind = [OpaWindowsUiNative]::GetWindow(
            $windowBehindTarget,
            $getWindowNext
        )
        if ($nextWindowBehind -eq $windowBehindTarget) {
            throw "Capture backdrop validation did not advance."
        }
        $windowBehindTarget = $nextWindowBehind
    }
    if ($windowBehindTarget -ne $Backdrop) {
        $behindProcessId = [uint32]0
        [void][OpaWindowsUiNative]::GetWindowThreadProcessId(
            $windowBehindTarget,
            [ref]$behindProcessId
        )
        $behindClassName = Get-WindowClassName -Window $windowBehindTarget
        throw (
            "Capture backdrop HWND $($Backdrop.ToInt64()) is not directly " +
            "behind target HWND $($Window.ToInt64()); found " +
            "$($windowBehindTarget.ToInt64()) (PID=$behindProcessId, " +
            "class='$behindClassName', visible=" +
            "$([OpaWindowsUiNative]::IsWindowVisible($windowBehindTarget)))."
        )
    }

    $candidate = [OpaWindowsUiNative]::GetWindow(
        $Window,
        $getWindowPrevious
    )
    $visitedWindows = 0
    while ($candidate -ne [IntPtr]::Zero) {
        $visitedWindows++
        if ($visitedWindows -gt 4096) {
            throw "Capture z-order validation exceeded its window limit."
        }
        if ([OpaWindowsUiNative]::IsWindowVisible($candidate)) {
            $candidateBounds = [OpaWindowsUiNative+Rect]::new()
            if ([OpaWindowsUiNative]::GetWindowRect(
                $candidate,
                [ref]$candidateBounds
            ) -and (Test-RectanglesIntersect `
                -First $ExpectedBounds `
                -Second $candidateBounds
            )) {
                $candidateProcessId = [uint32]0
                [void][OpaWindowsUiNative]::GetWindowThreadProcessId(
                    $candidate,
                    [ref]$candidateProcessId
                )
                $candidateClassName = Get-WindowClassName -Window $candidate
                throw (
                    "Visible HWND $($candidate.ToInt64()) overlaps the " +
                    "capture target above it in z-order " +
                    "(PID=$candidateProcessId, class='$candidateClassName', " +
                    "backdrop=$($candidate -eq $Backdrop), bounds=" +
                    "$($candidateBounds.Left),$($candidateBounds.Top)," +
                    "$($candidateBounds.Right),$($candidateBounds.Bottom))."
                )
            }
        }
        $nextCandidate = [OpaWindowsUiNative]::GetWindow(
            $candidate,
            $getWindowPrevious
        )
        if ($nextCandidate -eq $candidate) {
            throw "Capture z-order validation did not advance."
        }
        $candidate = $nextCandidate
    }
}

function Save-WindowImage {
    param(
        [IntPtr]$Window,
        [int]$ExpectedProcessId,
        [string]$Path
    )

    $resolvedPath = [IO.Path]::GetFullPath($Path)
    if ([IO.File]::Exists($resolvedPath)) {
        [IO.File]::Delete($resolvedPath)
    }
    Assert-CaptureTargetIdentity `
        -Window $Window `
        -ExpectedProcessId $ExpectedProcessId

    $rectangle = [OpaWindowsUiNative+Rect]::new()
    if (-not [OpaWindowsUiNative]::GetWindowRect($Window, [ref]$rectangle)) {
        throw "GetWindowRect failed."
    }
    $width = $rectangle.Right - $rectangle.Left
    $height = $rectangle.Bottom - $rectangle.Top
    if ($width -le 0 -or $height -le 0) {
        throw "Cannot capture a window with invalid bounds ${width}x${height}."
    }

    $virtualScreen = [Windows.Forms.SystemInformation]::VirtualScreen
    if ($rectangle.Left -lt $virtualScreen.Left -or
        $rectangle.Top -lt $virtualScreen.Top -or
        $rectangle.Right -gt $virtualScreen.Right -or
        $rectangle.Bottom -gt $virtualScreen.Bottom) {
        throw "Capture target bounds are outside the virtual screen."
    }

    $originalExtendedStyle = [OpaWindowsUiNative]::GetWindowLongPtr(
        $Window,
        $extendedStyleIndex
    ).ToInt64()
    $originalWasTopmost =
        ($originalExtendedStyle -band $windowExTopmost) -ne 0
    $originalPreviousWindow = [OpaWindowsUiNative]::GetWindow(
        $Window,
        $getWindowPrevious
    )
    $originalPreviousWasSameBand = $false
    if ($originalPreviousWindow -ne [IntPtr]::Zero -and
        [OpaWindowsUiNative]::IsWindow($originalPreviousWindow)) {
        $previousExtendedStyle = [OpaWindowsUiNative]::GetWindowLongPtr(
            $originalPreviousWindow,
            $extendedStyleIndex
        ).ToInt64()
        $previousWasTopmost =
            ($previousExtendedStyle -band $windowExTopmost) -ne 0
        $originalPreviousWasSameBand =
            $previousWasTopmost -eq $originalWasTopmost
    }

    $backdrop = [Windows.Forms.Form]::new()
    $backdropHandle = [IntPtr]::Zero
    $restoreSucceeded = $true
    try {
        $backdrop.AutoScaleMode = [Windows.Forms.AutoScaleMode]::None
        $backdrop.BackColor = [Drawing.Color]::FromArgb(128, 128, 128)
        $backdrop.FormBorderStyle = [Windows.Forms.FormBorderStyle]::None
        $backdrop.ShowInTaskbar = $false
        $backdrop.StartPosition = [Windows.Forms.FormStartPosition]::Manual
        $backdrop.Show()
        [Windows.Forms.Application]::DoEvents()
        $backdropHandle = $backdrop.Handle

        [void][OpaWindowsUiNative]::SetForegroundWindow($Window)
        Start-Sleep -Milliseconds 100
        if (-not [OpaWindowsUiNative]::SetWindowPos(
            $backdropHandle,
            $windowTopmost,
            $rectangle.Left,
            $rectangle.Top,
            $width,
            $height,
            $captureBackdropPositionFlags
        )) {
            throw "The controlled capture backdrop could not be positioned."
        }
        if (-not [OpaWindowsUiNative]::SetWindowPos(
            $Window,
            $windowTopmost,
            0,
            0,
            0,
            0,
            $captureTargetPositionFlags
        )) {
            throw "The capture target could not be placed above the backdrop."
        }
        if (-not [OpaWindowsUiNative]::SetWindowPos(
            $backdropHandle,
            $Window,
            $rectangle.Left,
            $rectangle.Top,
            $width,
            $height,
            $captureBackdropPositionFlags
        )) {
            throw "The capture backdrop could not be placed behind the target."
        }

        Assert-CaptureIsolation `
            -Window $Window `
            -Backdrop $backdropHandle `
            -ExpectedProcessId $ExpectedProcessId `
            -ExpectedBounds $rectangle

        $bitmap = [Drawing.Bitmap]::new(
            $width,
            $height,
            [Drawing.Imaging.PixelFormat]::Format32bppArgb
        )
        try {
            $graphics = [Drawing.Graphics]::FromImage($bitmap)
            try {
                $graphics.CopyFromScreen(
                    $rectangle.Left,
                    $rectangle.Top,
                    0,
                    0,
                    [Drawing.Size]::new($width, $height),
                    [Drawing.CopyPixelOperation]::SourceCopy
                )
            }
            finally {
                $graphics.Dispose()
            }
            Assert-CaptureIsolation `
                -Window $Window `
                -Backdrop $backdropHandle `
                -ExpectedProcessId $ExpectedProcessId `
                -ExpectedBounds $rectangle
            $bitmap.Save(
                $resolvedPath,
                [Drawing.Imaging.ImageFormat]::Png
            )
        }
        finally {
            $bitmap.Dispose()
        }
    }
    catch {
        if ([IO.File]::Exists($resolvedPath)) {
            [IO.File]::Delete($resolvedPath)
        }
        throw
    }
    finally {
        if ([OpaWindowsUiNative]::IsWindow($Window)) {
            $restoreBand = if ($originalWasTopmost) {
                $windowTopmost
            }
            else {
                $windowNotTopmost
            }
            $restoreSucceeded = [OpaWindowsUiNative]::SetWindowPos(
                $Window,
                $restoreBand,
                0,
                0,
                0,
                0,
                $captureTargetPositionFlags
            )
            if ($restoreSucceeded -and $originalPreviousWasSameBand -and
                [OpaWindowsUiNative]::IsWindow($originalPreviousWindow)) {
                $restoreSucceeded = [OpaWindowsUiNative]::SetWindowPos(
                    $Window,
                    $originalPreviousWindow,
                    0,
                    0,
                    0,
                    0,
                    $captureTargetPositionFlags
                )
            }
        }
        if ($backdropHandle -ne [IntPtr]::Zero -and
            [OpaWindowsUiNative]::IsWindow($backdropHandle)) {
            $backdrop.Close()
        }
        $backdrop.Dispose()
        if (-not $restoreSucceeded) {
            if ([IO.File]::Exists($resolvedPath)) {
                [IO.File]::Delete($resolvedPath)
            }
            throw "The capture target z-order could not be restored."
        }
    }
}

$previousForceSolid = [Environment]::GetEnvironmentVariable(
    "OPA_FORCE_SOLID_UI",
    "Process"
)
$previousForceRendererFallback = [Environment]::GetEnvironmentVariable(
    "OPA_FORCE_GDI_RENDERER",
    "Process"
)
$previousTestPassword = [Environment]::GetEnvironmentVariable(
    "OPA_UI_TEST_PASSWORD",
    "Process"
)
$previousTestConfirmation = [Environment]::GetEnvironmentVariable(
    "OPA_UI_TEST_CONFIRMATION",
    "Process"
)
if ($ForceSolid) {
    [Environment]::SetEnvironmentVariable("OPA_FORCE_SOLID_UI", "1", "Process")
}
else {
    [Environment]::SetEnvironmentVariable("OPA_FORCE_SOLID_UI", $null, "Process")
}
if ($ForceRendererFallback) {
    [Environment]::SetEnvironmentVariable(
        "OPA_FORCE_GDI_RENDERER",
        "1",
        "Process"
    )
}
else {
    [Environment]::SetEnvironmentVariable(
        "OPA_FORCE_GDI_RENDERER",
        $null,
        "Process"
    )
}

$application = $null
$failures = [Collections.Generic.List[string]]::new()
$records = [Collections.Generic.List[object]]::new()
$appearance = if ($ForceRendererFallback) {
    if ($ForceSolid) { "forced-solid-gdi-fallback" } else { "gdi-fallback" }
} elseif ($ForceSolid) {
    "forced-solid"
} else {
    "light"
}
$scalePercent = 0
$captionEvidence = $null
$forcedCompactRestoreValid = $false
$rangeValuePersistenceValid = $false

try {
    $application = Start-Process `
        -FilePath $executable `
        -ArgumentList "gui" `
        -WorkingDirectory $runtimeRoot `
        -PassThru
    $deadline = (Get-Date).AddSeconds(10)
    do {
        Start-Sleep -Milliseconds 100
        $application.Refresh()
        $root = $application.MainWindowHandle
    }
    while ($root -eq [IntPtr]::Zero -and
        -not $application.HasExited -and
        (Get-Date) -lt $deadline)

    if ($root -eq [IntPtr]::Zero) {
        throw "Management Window was not created."
    }

    $dpi = [OpaWindowsUiNative]::GetDpiForWindow($root)
    $scalePercent = [Math]::Round($dpi * 100 / 96.0)
    $backdropType = 0
    $backdropResult = [OpaWindowsUiNative]::DwmGetWindowAttribute(
        $root,
        $dwmSystemBackdropAttribute,
        [ref]$backdropType,
        4
    )
    $expectedBackdropType = if ($ForceSolid -or $ForceRendererFallback) {
        $dwmBackdropNone
    } else {
        $dwmBackdropMainWindow
    }
    if ($backdropResult -ne 0 -or
        $backdropType -ne $expectedBackdropType) {
        $failures.Add(
            "DWM backdrop was $backdropType (HRESULT $backdropResult); " +
            "expected $expectedBackdropType."
        )
    }

    $captionEvidence = Test-NativeCaption -Window $root

    Set-LogicalClientSize -Window $root -Width 960 -Height 680
    $captionEvidence = Test-NativeCaption -Window $root
    if (-not $captionEvidence.Valid) {
        $failures.Add(
            "Native caption styles or non-client bounds were invalid."
        )
    }
    $expandedBefore = Get-SidebarSnapshot -Root $root -Dpi $dpi
    Set-LogicalClientSize -Window $root -Width 640 -Height 480
    $forcedCompact = Get-SidebarSnapshot -Root $root -Dpi $dpi
    $compactFixtureText = Get-Content -LiteralPath $runtimeSettings -Raw
    $preferenceStayedExpanded =
        ([regex]::Matches(
            $compactFixtureText,
            '(?m)^SidebarForm=expanded\r?$'
        ).Count -eq 1) -and
        ([regex]::Matches(
            $compactFixtureText,
            '(?m)^SidebarExpandedWidth=240\r?$'
        ).Count -eq 1)
    Set-LogicalClientSize -Window $root -Width 960 -Height 680
    $expandedAfter = Get-SidebarSnapshot -Root $root -Dpi $dpi
    $forcedCompactRestoreValid =
        $expandedBefore.Width -eq $fixtureExpandedWidth -and
        $expandedBefore.DividerVisible -and
        $forcedCompact.Width -eq $compactSidebarWidth -and
        -not $forcedCompact.DividerVisible -and
        $preferenceStayedExpanded -and
        $expandedAfter.Width -eq $fixtureExpandedWidth -and
        $expandedAfter.DividerVisible
    if (-not $forcedCompactRestoreValid) {
        $failures.Add(
            "Forced Compact did not preserve and restore the Expanded " +
            "Sidebar preference."
        )
    }

    foreach ($frame in $frames) {
        Set-LogicalClientSize `
            -Window $root `
            -Width $frame.Width `
            -Height $frame.Height

        $descendants = Get-DescendantWindows -Window $root
        $pageHost = Get-PageHost -Root $root -Descendants $descendants
        if ($pageHost -eq [IntPtr]::Zero) {
            throw "The page host was not found."
        }
        $expectCompact = $frame.Width -lt 800
        $sidebarSnapshot = Get-SidebarSnapshot -Root $root -Dpi $dpi
        $expectedSidebarWidth = if ($expectCompact) {
            $compactSidebarWidth
        } else {
            $fixtureExpandedWidth
        }
        $sidebarLayoutValid =
            $sidebarSnapshot.Width -eq $expectedSidebarWidth -and
            $sidebarSnapshot.DividerVisible -eq (-not $expectCompact)
        if (-not $sidebarLayoutValid) {
            $failures.Add(
                "$($frame.Width)x$($frame.Height): Sidebar was " +
                "$($sidebarSnapshot.Width) logical units and Divider " +
                "visibility was $($sidebarSnapshot.DividerVisible)."
            )
        }
        $password = Get-ControlById `
            -Descendants $descendants `
            -Id $passwordControl
        $passwordConfirmation = Get-ControlById `
            -Descendants $descendants `
            -Id $passwordConfirmationControl
        if ($password -eq [IntPtr]::Zero -or
            $passwordConfirmation -eq [IntPtr]::Zero) {
            throw "Password controls were not found."
        }
        $discardDraft = Get-ControlById `
            -Descendants $descendants `
            -Id $discardDraftControl
        if ($discardDraft -eq [IntPtr]::Zero) {
            throw "Discard Draft control was not found."
        }
        [void][OpaWindowsUiNative]::SendMessage(
            $root,
            $wmCommand,
            [IntPtr]$discardDraftControl,
            $discardDraft
        )
        Start-Sleep -Milliseconds 100

        $client = [OpaWindowsUiNative+Rect]::new()
        [void][OpaWindowsUiNative]::GetClientRect($root, [ref]$client)
        $actualLogicalWidth = [Math]::Round(
            ($client.Right - $client.Left) * 96.0 / $dpi
        )
        $actualLogicalHeight = [Math]::Round(
            ($client.Bottom - $client.Top) * 96.0 / $dpi
        )
        if ($actualLogicalWidth -ne $frame.Width -or
            $actualLogicalHeight -ne $frame.Height) {
            $failures.Add(
                "$($frame.Width)x$($frame.Height): actual client is " +
                "${actualLogicalWidth}x${actualLogicalHeight}."
            )
        }

        $hostRectangle = [OpaWindowsUiNative+Rect]::new()
        [void][OpaWindowsUiNative]::GetWindowRect(
            $pageHost,
            [ref]$hostRectangle
        )
        $expectedDraftHeight = [Math]::Round(64 * $dpi / 96.0)
        $clientBottomPoint = [OpaWindowsUiNative+Point]::new()
        $clientBottomPoint.Y = $client.Bottom
        [void][OpaWindowsUiNative]::ClientToScreen(
            $root,
            [ref]$clientBottomPoint
        )
        $clientBottomScreen = $clientBottomPoint.Y
        $actualDraftHeight = $clientBottomScreen - $hostRectangle.Bottom
        $pageParentValid =
            [OpaWindowsUiNative]::GetParent($password) -eq $pageHost
        $draftBoundaryValid =
            [Math]::Abs($actualDraftHeight - $expectedDraftHeight) -le 2
        if (-not $pageParentValid) {
            $failures.Add(
                "$($frame.Width)x$($frame.Height): password is outside page host."
            )
        }
        if (-not $draftBoundaryValid) {
            $failures.Add(
                "$($frame.Width)x$($frame.Height): Draft boundary differs by " +
                "$([Math]::Abs($actualDraftHeight - $expectedDraftHeight)) px."
            )
        }

        Invoke-Navigation `
            -Root $root `
            -Descendants $descendants `
            -Id $navigationOverview
        $overviewPath = Join-Path $evidence (
            "$($frame.Width)x$($frame.Height)-${scalePercent}-${appearance}-" +
            "overview-clean.png"
        )
        Save-WindowImage `
            -Window $root `
            -ExpectedProcessId $application.Id `
            -Path $overviewPath
        $overviewContentValid = Test-ImageContent -Path $overviewPath
        if ($ForceRendererFallback -and -not $overviewContentValid) {
            $failures.Add(
                "$($frame.Width)x$($frame.Height): GDI fallback Overview " +
                "capture was blank or visually uniform."
            )
        }

        Invoke-Navigation `
            -Root $root `
            -Descendants $descendants `
            -Id $navigationAutomaticUnlock
        $testPassword = [Guid]::NewGuid().ToString("N")
        $testConfirmation = [Guid]::NewGuid().ToString("N")
        [void][OpaWindowsUiNative]::SendMessage(
            $password,
            $wmSetText,
            [IntPtr]::Zero,
            $testPassword
        )
        [void][OpaWindowsUiNative]::SendMessage(
            $passwordConfirmation,
            $wmSetText,
            [IntPtr]::Zero,
            $testConfirmation
        )
        [Environment]::SetEnvironmentVariable(
            "OPA_UI_TEST_PASSWORD",
            $testPassword,
            "Process"
        )
        [Environment]::SetEnvironmentVariable(
            "OPA_UI_TEST_CONFIRMATION",
            $testConfirmation,
            "Process"
        )
        $testPassword = $null
        $testConfirmation = $null
        Start-Sleep -Milliseconds 150

        $automaticTopPath = Join-Path $evidence (
            "$($frame.Width)x$($frame.Height)-${scalePercent}-${appearance}-" +
            "automatic-invalid-top.png"
        )
        Save-WindowImage `
            -Window $root `
            -ExpectedProcessId $application.Id `
            -Path $automaticTopPath
        $automaticTopContentValid = Test-ImageContent -Path $automaticTopPath
        if ($ForceRendererFallback -and -not $automaticTopContentValid) {
            $failures.Add(
                "$($frame.Width)x$($frame.Height): GDI fallback form " +
                "capture was blank or visually uniform."
            )
        }

        [void][OpaWindowsUiNative]::SendMessage(
            $pageHost,
            $wmVerticalScroll,
            [IntPtr]$scrollBottom,
            [IntPtr]::Zero
        )
        Start-Sleep -Milliseconds 150
        $bottomPosition = Get-ScrollPosition -Window $pageHost
        $automaticBottomPath = Join-Path $evidence (
            "$($frame.Width)x$($frame.Height)-${scalePercent}-${appearance}-" +
            "automatic-invalid-bottom.png"
        )
        Save-WindowImage `
            -Window $root `
            -ExpectedProcessId $application.Id `
            -Path $automaticBottomPath
        $automaticBottomContentValid = Test-ImageContent `
            -Path $automaticBottomPath
        if ($ForceRendererFallback -and -not $automaticBottomContentValid) {
            $failures.Add(
                "$($frame.Width)x$($frame.Height): GDI fallback scrolled " +
                "capture was blank or visually uniform."
            )
        }

        Invoke-Navigation `
            -Root $root `
            -Descendants $descendants `
            -Id $navigationOverview
        Invoke-Navigation `
            -Root $root `
            -Descendants $descendants `
            -Id $navigationAutomaticUnlock
        $retainedPosition = Get-ScrollPosition -Window $pageHost
        if ($retainedPosition -ne $bottomPosition) {
            $failures.Add(
                "$($frame.Width)x$($frame.Height): page scroll was not retained."
            )
        }

        $probeResult = Invoke-UiaProbe `
            -Root $root `
            -ProcessId $application.Id `
            -SelectedControlId $navigationAutomaticUnlock `
            -ExpectEffectiveCompact $expectCompact `
            -ExpectPreferenceCompact $false `
            -SetDividerValue $null
        $probeOutput = $probeResult.Output
        $probeExit = $probeResult.ExitCode
        [Environment]::SetEnvironmentVariable(
            "OPA_UI_TEST_PASSWORD",
            $null,
            "Process"
        )
        [Environment]::SetEnvironmentVariable(
            "OPA_UI_TEST_CONFIRMATION",
            $null,
            "Process"
        )
        $probePath = Join-Path $evidence (
            "$($frame.Width)x$($frame.Height)-${scalePercent}-${appearance}-" +
            "uia-tree.tsv"
        )
        $probeOutput | Out-File -LiteralPath $probePath -Encoding utf8
        if ($probeExit -ne 0) {
            $failures.Add(
                "$($frame.Width)x$($frame.Height): UI Automation probe failed."
            )
        }

        $records.Add([pscustomobject]@{
            Frame = "$($frame.Width)x$($frame.Height)"
            Dpi = $dpi
            ScalePercent = $scalePercent
            ActualClient = "${actualLogicalWidth}x${actualLogicalHeight}"
            Navigation = if ($frame.Width -lt 800) { "compact" } else { "full" }
            Sidebar = if ($sidebarLayoutValid) { "PASS" } else { "FAIL" }
            PageParent = if ($pageParentValid) { "PASS" } else { "FAIL" }
            DraftBoundary = if ($draftBoundaryValid) { "PASS" } else { "FAIL" }
            ScrollBottom = $bottomPosition
            ScrollRetained = if ($retainedPosition -eq $bottomPosition) {
                "PASS"
            } else {
                "FAIL"
            }
            UiaNavigation = if ($probeExit -eq 0) { "PASS" } else { "FAIL" }
            NativeCaption = if ($captionEvidence.Valid) { "PASS" } else { "FAIL" }
            ForcedCompactRestore = if ($forcedCompactRestoreValid) {
                "PASS"
            } else {
                "FAIL"
            }
            RangeValuePersistence = "PENDING"
            Renderer = if ($ForceRendererFallback) {
                "GDI-FALLBACK"
            } else {
                "DIRECT2D"
            }
            ImageContent = if (
                $overviewContentValid -and
                $automaticTopContentValid -and
                $automaticBottomContentValid
            ) {
                "PASS"
            } else {
                "FAIL"
            }
            Backdrop = if ($backdropType -eq $dwmBackdropMainWindow) {
                "MAINWINDOW"
            } elseif ($backdropType -eq $dwmBackdropNone) {
                "NONE"
            } else {
                "$backdropType"
            }
        })
    }

    Set-LogicalClientSize -Window $root -Width 960 -Height 680
    $rangeProbe = Invoke-UiaProbe `
        -Root $root `
        -ProcessId $application.Id `
        -SelectedControlId $navigationAutomaticUnlock `
        -ExpectEffectiveCompact $false `
        -ExpectPreferenceCompact $false `
        -SetDividerValue $rangeValueTestWidth
    $rangeProbePath = Join-Path $evidence (
        "range-value-${scalePercent}-${appearance}-uia-tree.tsv"
    )
    $rangeProbe.Output | Out-File `
        -LiteralPath $rangeProbePath `
        -Encoding utf8
    Start-Sleep -Milliseconds 150
    $rangeSettingsText = Get-Content -LiteralPath $runtimeSettings -Raw
    $rangeSnapshot = Get-SidebarSnapshot -Root $root -Dpi $dpi
    $passwordUnchanged = -not [regex]::IsMatch(
        $rangeSettingsText,
        '(?m)^Password=[^\r\n]+'
    )
    $loginUnlockUnchanged =
        ([regex]::Matches(
            $rangeSettingsText,
            '(?m)^LoginUnlock=false\r?$'
        ).Count -eq 1)
    $residentStartupUnchanged =
        ([regex]::Matches(
            $rangeSettingsText,
            '(?m)^ResidentStartup=false\r?$'
        ).Count -eq 1)
    $delayUnchanged =
        ([regex]::Matches(
            $rangeSettingsText,
            '(?m)^DelaySeconds=20\r?$'
        ).Count -eq 1)
    $timeoutUnchanged =
        ([regex]::Matches(
            $rangeSettingsText,
            '(?m)^TimeoutSeconds=90\r?$'
        ).Count -eq 1)
    $closePreferenceUnchanged =
        ([regex]::Matches(
            $rangeSettingsText,
            '(?m)^ClosePreference=ask\r?$'
        ).Count -eq 1)
    $functionalSettingsUnchanged =
        $passwordUnchanged -and
        $loginUnlockUnchanged -and
        $residentStartupUnchanged -and
        $delayUnchanged -and
        $timeoutUnchanged -and
        $closePreferenceUnchanged
    $rangeValuePersistenceValid =
        $rangeProbe.ExitCode -eq 0 -and
        $rangeSnapshot.Width -eq $rangeValueTestWidth -and
        $functionalSettingsUnchanged -and
        ([regex]::Matches(
            $rangeSettingsText,
            '(?m)^SidebarForm=expanded\r?$'
        ).Count -eq 1) -and
        ([regex]::Matches(
            $rangeSettingsText,
            '(?m)^SidebarExpandedWidth=248\r?$'
        ).Count -eq 1)
    if (-not $rangeValuePersistenceValid) {
        $failures.Add(
            "UI Automation RangeValue.SetValue did not update and persist " +
            "the isolated Sidebar width (probe=$($rangeProbe.ExitCode), " +
            "layout=$($rangeSnapshot.Width), " +
            "functional=$functionalSettingsUnchanged, " +
            "password=$passwordUnchanged, login=$loginUnlockUnchanged, " +
            "resident=$residentStartupUnchanged, delay=$delayUnchanged, " +
            "timeout=$timeoutUnchanged, close=$closePreferenceUnchanged)."
        )
    }
    foreach ($record in $records) {
        $record.RangeValuePersistence = if ($rangeValuePersistenceValid) {
            "PASS"
        } else {
            "FAIL"
        }
    }
}
finally {
    if ($null -ne $application -and -not $application.HasExited) {
        Stop-Process -Id $application.Id -Force
        [void]$application.WaitForExit(2000)
    }
    [Environment]::SetEnvironmentVariable(
        "OPA_FORCE_SOLID_UI",
        $previousForceSolid,
        "Process"
    )
    [Environment]::SetEnvironmentVariable(
        "OPA_FORCE_GDI_RENDERER",
        $previousForceRendererFallback,
        "Process"
    )
    [Environment]::SetEnvironmentVariable(
        "OPA_UI_TEST_PASSWORD",
        $previousTestPassword,
        "Process"
    )
    [Environment]::SetEnvironmentVariable(
        "OPA_UI_TEST_CONFIRMATION",
        $previousTestConfirmation,
        "Process"
    )
    $resolvedRuntimeRoot = [IO.Path]::GetFullPath($runtimeRoot)
    $resolvedTemporaryRoot = [IO.Path]::GetFullPath([IO.Path]::GetTempPath())
    if (-not $resolvedRuntimeRoot.StartsWith(
        $resolvedTemporaryRoot,
        [StringComparison]::OrdinalIgnoreCase
    ) -or -not [IO.Path]::GetFileName($resolvedRuntimeRoot).StartsWith(
        "opa-windows-ui-verification-",
        [StringComparison]::Ordinal
    )) {
        throw "Refusing to remove an unexpected runtime directory."
    }
    if (Test-Path -LiteralPath $resolvedRuntimeRoot) {
        Remove-Item -LiteralPath $resolvedRuntimeRoot -Recurse -Force
    }
}

$reportPath = Join-Path $evidence "${appearance}-${scalePercent}-report.tsv"
$records | Export-Csv -LiteralPath $reportPath -Delimiter "`t" -NoTypeInformation
$records | Format-Table -AutoSize

if ($failures.Count -ne 0) {
    foreach ($failure in $failures) {
        Write-Error $failure
    }
    exit 1
}

Write-Host "Windows UI verification passed. Evidence: $evidence"
