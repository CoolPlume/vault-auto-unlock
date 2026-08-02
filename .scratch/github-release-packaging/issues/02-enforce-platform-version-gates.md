# Enforce Deployment Floors and Compatibility Advisories

Status: ready-for-human

Blocked by: 01

Spec: [../spec.md](../spec.md)

## Work

- Model the Deployment Floor, Validated macOS Baseline, Validated Windows Baseline, Compatibility Advisory, and Unsupported Platform Gate with typed results rather than localized strings.
- Set the macOS arm64 Deployment Floor to macOS 15 and the no-advisory baseline to macOS 26. Refuse earlier systems before product operations and availability-check every API needed at the floor.
- Set the Windows x64 Deployment Floor to build `19045` and the no-advisory baseline to build `26200`. Enforce the same policy in both the Inno installer contract and `VaultAutoUnlock.exe` so a copied payload cannot bypass it.
- Present one non-blocking advisory per Management Window process, write it to standard error for explicit CLI invocation, and keep Login Unlock/Resident Startup silent until a later Manual Open.
- Provide deterministic injection points/tests for below-floor, advisory-range, and baseline-range versions without claiming that synthetic version tests establish real compatibility.
- Declare an evidence target for every version gate: deterministic floor/policy checks target `tag/CI`, while the named baseline runtime target is `real host`; local checks remain `Source` and never become a runtime `Pass`.

## Acceptance

- macOS `< 15` and Windows `< 19045` produce a stable unsupported-system result and never attempt Automatic Unlock, Settings mutation, startup mutation, or Resident Mode.
- macOS `15` and Windows `19045-26199` continue with an “untested, compatibility not guaranteed” advisory that does not replace Last Result or change an operation outcome.
- Only the exact named validated baselines (macOS 26 Tahoe arm64 and Windows 11 25H2 x64 at build 26200 or later within that named release) omit the version advisory; other versions remain `Untested`.
- Any other in-floor or above-baseline release family, including macOS versions above 26 and Windows releases outside Windows 11 25H2, receives the same advisory and stays `Untested`.
- Explicit CLI, Login Unlock, Resident Startup, and later Manual Open behavior matches the spec in automated contract tests.
- The matrix keeps advisory-range systems `Untested`; no runtime `Pass` is inferred from these tests.

## Comments

- This issue implements version policy only. Real acceptance is limited to issues 10 and 11.
- 2026-08-02 source audit: typed macOS/Windows version gates and deterministic advisory-target tests are present for the confirmed floors and baselines. Their evidence remains `Source`; macOS 15 and Windows builds `19045-26199` remain deliberately `Untested`, and no compatibility `Pass` is claimed.
- The remaining platform observations belong to the exact-artifact acceptance in issues 10 and 11, so this ticket is handed to `ready-for-human` without changing either runtime gate.
- 2026-08-02 documentation-only contract update: advisory semantics now state that only the exact named baselines omit advisories; all other in-floor and above-baseline versions are `Untested`, and each gate names its evidence target. No status or runtime evidence changed.
