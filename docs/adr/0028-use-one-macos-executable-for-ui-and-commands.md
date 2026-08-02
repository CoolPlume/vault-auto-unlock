# Use One macOS Executable for UI and Commands

The macOS application bundle will contain one main executable that selects
AppKit application behavior for Finder launches and `gui`, `setup`, `tray`, or
`startup` requests, and headless behavior for explicit `probe`, `test`, and
`autounlock` commands. The `startup` path remains visually headless but uses the
AppKit lifecycle when Resident Startup or notification delivery requires it; it
never shows the Management Window or Dock icon. UI requests will activate or
direct the existing application instance, command modes retain stable exit
codes, and the local delivery will not install a second CLI executable or a
shell-path link.
