# Require the Official Stable 1Password Identity

Automatic Unlock on macOS will target only processes belonging to the official stable application with bundle identifier `com.1password.1password` and signing Team ID `2BUA8C4S2C`. Beta, nightly, re-signed, unverifiable, and name-only matches are unsupported rather than accepted through a permissive fallback, keeping credential submission bound to a Trusted 1Password Application.
