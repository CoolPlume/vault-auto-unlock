# Modernize Win32 with Direct2D and DirectWrite

Status: superseded by ADR-0037

The Windows Management Window will retain its dependency-free Win32 host and native accessibility boundaries while replacing its GDI-era presentation with Direct2D, DirectWrite, public DWM backdrops, and Windows theme APIs. Native HWND controls remain where they provide text input, IME, keyboard, and UI Automation behavior, while the surrounding visual layer adopts the shared modern hierarchy. WinUI 3, the Windows App SDK, Qt, WebView, and third-party UI runtimes are rejected because their deployment cost would break the single-executable product shape; in exchange, this project owns component styling, fallback rendering, and accessibility verification.
