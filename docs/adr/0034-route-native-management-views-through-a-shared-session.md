# Route Native Management Views through a Shared Session

Clarification: ADR-0037 changed the Windows native View and operation-host
adapter from Win32 HWND presentation to WinUI 3 and DispatcherQueue. The shared
`ManagementSession` boundary remains unchanged.

Windows and macOS Management Windows will route user intents through one shared `ManagementSession`, which owns management-flow sequencing and exposes immutable presentation state plus typed effects while keeping native controls and system interactions in platform presentation adapters. Background work remains synchronous in the Application Core and is scheduled, cancelled, and returned to the UI thread by platform `ManagementOperationHost` adapters; this preserves native WinUI 3 and AppKit experiences while preventing their Views from duplicating application behavior or directly coordinating capability adapters.
