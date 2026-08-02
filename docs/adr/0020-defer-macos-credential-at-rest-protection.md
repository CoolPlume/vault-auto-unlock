# Defer macOS Credential-at-Rest Protection

The current macOS adaptation will keep the saved password as plaintext in the Settings File rather than integrate with macOS Keychain because Credential-at-Rest Protection is deferred for this phase. Existing runtime safeguards remain required, including 1Password signature verification, unambiguous target selection and revalidation, password masking and memory clearing, and the prohibition against exposing the password through Last Result or logs.
