# Keep the Shared Core and macOS Production Application Dependency-Free

Status: accepted

Clarification: ADR-0037 established a Windows-only exception for the self-contained Windows App SDK, WIL, and their supported runtime dependencies. This decision continues to govern the shared Core and macOS production application; it no longer claims that the complete cross-platform product has no production dependencies.

The shared Core and macOS production application will depend only on the C++ standard library and native operating-system frameworks. Shared dependency injection, state machines, settings, and asynchronous work will not introduce runtime frameworks, and the macOS product remains one native application bundle without a separate helper executable. Windows retains one first-party executable entry point but is delivered as the self-contained directory defined by ADR-0037, not as a one-file payload. Test-only dependencies require a separately demonstrated need rather than arriving implicitly with production work.
