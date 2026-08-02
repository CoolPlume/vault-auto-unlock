# Separate Native Frontends from an In-Process Shared Backend

Status: accepted

Windows and macOS will share one in-process C++ Shared Application Backend while each platform owns a separate Native Platform Frontend. The boundary is architectural rather than inter-process: it introduces no backend service, daemon, helper executable, or credential-bearing backend IPC channel. Existing platform activation mechanisms may remain for single-instance and wake-up routing, but they must not carry the saved password or become a second application protocol. This clarifies ADR-0005 and ADR-0034 while preserving the single-application delivery shape, avoiding a new credential-bearing IPC surface, and keeping signing, lifecycle, and security-software reputation attached to the smallest practical set of binaries.
