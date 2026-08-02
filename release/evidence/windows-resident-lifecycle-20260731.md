# Historical Windows Resident Lifecycle Failure

Status: Fail

This is a sanitized record of a historical local smoke run. It is not evidence
for an official Draft Setup and cannot satisfy Windows release acceptance.

- Timestamp (UTC): `2026-07-31T16:30:43.2749212Z`
- Host: Windows 11 25H2 x64, build `26200`, UBR `8973`
- Windows release: `11 25H2`
- Source executable SHA-256: `E3DBFB4DABC376DCA87E2E735B7FD6C8782F4381AE478208B5BBACB20D7DEFCA`
- Payload manifest SHA-256: `DCDB98D12EC8472D6F59EDBDCA5FDFCA82E3F7BB204056FA2A33D4FFC774BEA8`
- Completed cases: `3`
- Explorer restart: not run
- OS shutdown: not run

Observed failure: the secondary `AppInstance` did not finish activation
redirection.

The original local staging path and machine-specific user path are intentionally
omitted. A replacement run must use the exact official Draft Setup and record
its own public, redacted evidence before the Windows lifecycle gate can become
`Pass`.
