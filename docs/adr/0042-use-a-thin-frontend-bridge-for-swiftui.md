# Use a Thin Frontend Bridge for SwiftUI

Status: accepted

The macOS Native Platform Frontend will use SwiftUI for its views and a thin Objective-C++ Frontend Bridge to call the in-process C++ Shared Application Backend. The bridge translates immutable renderable state and typed intents, contains no product rules, and does not retain credential material; the C++ backend remains the owner of management sequencing, validation, cancellation, timeout, and result semantics. The backend is linked into the same signed application bundle, with no XPC service, daemon, helper, or runtime credential channel. This supersedes ADR-0024's AppKit View choice while retaining its single-application and shared-core constraints.
