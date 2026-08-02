# Use native Win32 for the Management Window

Status: superseded by ADR-0037

The first Windows Management Window will use Win32 and Windows Common Controls rather than Qt, WebView, or the Windows App SDK. This keeps the application a dependency-free single executable and integrates directly with the existing C++ and UI Automation code; visual refinement is intentionally deferred behind the window's functional boundary.
