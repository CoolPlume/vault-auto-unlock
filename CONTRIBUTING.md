# Contributing

Issues and pull requests are welcome. Maintainers may decline work that does
not fit the product scope, and the project does not promise support or response
times.

## Before opening an Issue

- Use a public Issue for ordinary defects and feature proposals.
- Use GitHub private vulnerability reporting for security-sensitive reports.
- Search existing Issues first and include the exact application version,
  operating-system build, and reproducible steps.
- Do not upload credentials, `settings.ini`, private machine evidence, or
  unredacted accessibility/UI Automation output.

## Pull requests

- Keep changes focused and preserve the shared Domain/Application boundaries.
- Add or update tests for changed behavior.
- Keep platform runtime claims separate: macOS evidence does not establish a
  Windows Pass, and Windows evidence does not establish a macOS Pass.
- Do not add telemetry, network access, automatic downloads, a new dependency,
  or a credential-storage mechanism without an explicit architecture decision.
- Do not include generated release binaries or local evidence.

By submitting a contribution, you agree that it is provided under the
repository's MIT License. No separate CLA or DCO is required.
