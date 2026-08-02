# Keep Platform Capabilities Behind Shared Backend Ports

Status: accepted

The Shared Application Backend will own product semantics and narrow, typed contracts for Platform Capabilities; macOS and Windows will provide separate Platform Capability Adapters for their Accessibility/UI Automation, startup registration, notification, storage, and identity APIs. The adapters must preserve the shared outcomes and security preconditions, but their system-call implementations do not need to be identical. This keeps platform-specific behavior testable and replaceable without weakening the shared backend boundary or forcing a lowest-common-denominator UI/runtime.
