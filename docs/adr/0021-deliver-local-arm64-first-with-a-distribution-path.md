# Deliver Local arm64 First with a Distribution Path

Historical local-delivery rule: the first complete macOS delivery was an arm64 application for the current Mac, without a public installer, Developer ID signature, or notarization. Architecture, signing identity, bundle identifier, entitlements, and packaging remained build-time concerns rather than Application Core assumptions so a later Universal 2 signed and notarized release would not require redesigning product behavior.

Historical scope: this decision records the first local-delivery milestone and retains the separation between product behavior and build-time distribution concerns. ADR-0048 supersedes its assumption that a later public release will use Developer ID signing and notarization. The current public distribution deliberately uses unsigned artifacts with CI provenance and makes no commitment to a future signing model.
