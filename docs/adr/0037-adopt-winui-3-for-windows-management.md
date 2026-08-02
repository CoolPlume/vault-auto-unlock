# Adopt WinUI 3 for the Windows Management Window

Status: accepted

The Windows Management Window will move from a custom Win32 presentation stack to WinUI 3 and the Windows App SDK, using native C++/WinRT XAML with code-behind, Windows Implementation Library (WIL), and built-in WinUI controls, primitives, visual states, system materials, animation, and accessibility behavior. This keeps the shared Core and `ManagementSession` free of WinRT types and preserves focused platform seams for settings, startup registration, Last Result persistence, trusted 1Password UI Automation, notification-area integration, and the small amount of HWND/AppWindow interop that has no Windows App SDK equivalent. The current `CommunityToolkit.WinUI.Controls.Sizers` and `CommunityToolkit.WinUI.Controls.SettingsControls` packages expose managed assets rather than a native projection, so this native architecture will not add the CLR, split out a C# UI, or depend on those controls solely to reuse them.

## Consequences

The official Windows application build becomes an MSBuild `.vcxproj` that restores pinned NuGet packages and produces an unpackaged, self-contained directory payload with the supported Hybrid CRT arrangement; CMake remains responsible for the shared Core, tests, and macOS, but is no longer the canonical Windows application build. The complete directory is the portable delivery unit: users may unpack or copy it and run the application in place without a formal installation. Install, update, repair, and uninstall workflows are deferred to a separate decision.

One first-party GUI-subsystem executable continues to own GUI, CLI, startup, and automation entry paths: its custom entry point dispatches headless CLI and Login Unlock paths without starting XAML or UI, while interactive and Resident Mode paths initialize WinUI on an STA. Self-contained Windows App SDK bootstrap code may load runtime modules before command dispatch, so the contract is that headless paths do not initialize XAML/UI, not that they load no Windows App SDK modules; likewise, one first-party executable entry point does not mean single-file delivery.

This decision fully supersedes ADR-0003 and ADR-0036, creates a Windows-only exception to ADR-0017's production dependency rule, and supersedes ADR-0033 only where that decision prohibits the Windows App SDK. It reaffirms ADR-0002's single first-party executable architecture while clarifying its deployment shape.
