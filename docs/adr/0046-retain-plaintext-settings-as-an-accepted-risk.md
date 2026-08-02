# Retain Plaintext Settings as an Accepted Risk

Status: accepted

This architecture change will retain the existing plaintext `settings.ini` contract rather than introduce Keychain, DPAPI, or Credential Manager. The risk is explicit: the containing directory and file permissions are the user's responsibility, and Release Trust Gate evidence must not claim Credential-at-Rest Protection. The Shared Application Backend, Frontend Bridges, Last Result, diagnostics, notifications, and release metadata must never expose the password; macOS keeps its existing `0600` file mode, while Windows keeps its existing directory-storage behavior. This reaffirms ADR-0001 and ADR-0020 for the current scope and leaves secure-storage migration as a separate future decision.
