# Submit Only to the Main 1Password Lock Window

The macOS unlock adapter will submit the saved password only to one revalidated Supported Lock Window within a Trusted 1Password Application. Account sign-in, first-run setup, update, Quick Access, browser-authorization, multiple-password-field, and otherwise unrecognized contexts will return an unsupported or ambiguous result instead of using a secure-field count or button label as sufficient authorization to submit.
