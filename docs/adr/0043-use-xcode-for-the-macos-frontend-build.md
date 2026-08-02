# Use Xcode for the macOS Frontend Build

Status: accepted

The macOS production application will be built by an Xcode project containing the SwiftUI Native Platform Frontend, its Objective-C++ Frontend Bridge, and macOS Platform Capability Adapters. CMake remains the authoritative build for the Shared Application Backend and cross-platform contract tests, but no longer owns the production macOS UI target. This supersedes ADR-0024's prohibition on a separate Xcode project while retaining a single signed `.app`, a shared C++ backend, and no runtime helper process; the Xcode target becomes the place where SwiftUI resources, entitlements, signing, archiving, and notarization are assembled.
