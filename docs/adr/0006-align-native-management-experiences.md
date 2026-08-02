# Align native Management Window experiences

Clarification: ADR-0037 replaced the original Windows Win32 View with a native
WinUI 3 View. This decision's Functional Parity, shared presentation boundary,
and separate platform Views remain in force.

Windows and macOS will present the same Management Window information architecture, actions, defaults, and visual hierarchy, while each platform may adapt window behavior and persistent status interactions to its native conventions. The shared `ManagementSession` will own renderable state, user actions, validation, asynchronous-operation state, and error mapping; the WinUI 3 and AppKit Views will render that state and forward events. The native Views remain separate rather than forcing both platforms into a cross-platform widget toolkit.
