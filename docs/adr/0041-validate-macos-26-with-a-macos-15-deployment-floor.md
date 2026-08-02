# Validate macOS 26 with a macOS 15 Deployment Floor

Status: accepted

The macOS Native Platform Frontend will declare macOS 15 as its Deployment Floor and use macOS 26 as the Validated macOS Baseline. Releases from macOS 15 through 25 will continue normally after a non-blocking Compatibility Advisory; the application will not add a version-based rejection path. SwiftUI and other newer system APIs must have availability-checked fallbacks for the Deployment Floor. This clarifies ADR-0018's macOS 15 deployment decision and aligns its validation policy with the existing Windows advisory model.
