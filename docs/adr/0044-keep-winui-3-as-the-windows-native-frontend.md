# Keep WinUI 3 as the Windows Native Frontend

Status: accepted

The Windows Native Platform Frontend will remain WinUI 3 / Windows App SDK / C++/WinRT and will call the Shared Application Backend through a narrow Windows Frontend Bridge. It will not revert to the legacy Win32 View or introduce Qt, Electron, or another cross-platform UI runtime. This reaffirms ADR-0037 and pairs its native Windows boundary with the SwiftUI and Objective-C++ boundary selected for macOS, while preserving Functional Parity rather than pixel-identical controls.
