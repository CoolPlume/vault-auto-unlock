# Distribute outside the Mac App Store

Historical distribution assumption (superseded for the public product by
ADR-0048): a future public macOS release would use Developer ID signing and
Apple notarization for direct distribution rather than target the Mac App
Store. The application will not enable App Sandbox because its core behavior
depends on cross-application Accessibility inspection and credential
submission, explicit command modes, and its established non-container Settings
File; this local architectural constraint remains active, while the public
release's unsigned-artifact decision now governs publisher identity.
