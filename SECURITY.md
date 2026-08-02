# Security Policy

## Supported versions

Only the latest published stable release receives security fixes. Drafts,
development builds, older stable releases, and locally modified builds are not
supported release channels.

## Report a vulnerability privately

Use **Security → Report a vulnerability** in the public GitHub repository.
Private vulnerability reporting must be enabled before the first stable
release. Do not disclose a suspected vulnerability in a public Issue.

Include the affected version, operating system, reproduction steps, impact,
and the smallest safe diagnostic sample. Never attach or paste:

- a real 1Password account password;
- `settings.ini` or another credential-bearing file;
- tokens, signing material, or private keys;
- an unredacted screenshot, accessibility tree, or UI Automation export that
  contains sensitive data.

The project does not promise a bug bounty, a fixed response time, or a specific
disclosure date. Reports will be reviewed and coordinated on a best-effort
basis.

## Security boundary

Vault Auto Unlock stores the configured 1Password account password as
plaintext local data. This is an accepted and prominently disclosed product
risk, not a vulnerability report by itself. A report is still welcome when the
application exposes that credential outside the documented Settings File,
sends it over a network, includes it in diagnostics, targets an untrusted app,
or bypasses the required user acknowledgement.
