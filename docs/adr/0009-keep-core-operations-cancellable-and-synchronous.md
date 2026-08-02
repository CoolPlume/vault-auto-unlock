# Keep Core operations cancellable and synchronous

Clarification: ADR-0037 replaced the original Windows Win32 shell with WinUI 3,
which returns worker completions through its DispatcherQueue adapter. The
synchronous, cancellable Core contract remains unchanged.

Application Core operations will be synchronous value-returning functions that accept `std::stop_token` where cancellation is meaningful, while WinUI 3 and AppKit shells schedule them through their platform operation-host adapters. Time and waiting will be injectable for deterministic tests, and results will be returned as values rather than producing UI, file, or notification side effects; a custom coroutine task runtime is deferred until a concrete second scheduler requires it.
