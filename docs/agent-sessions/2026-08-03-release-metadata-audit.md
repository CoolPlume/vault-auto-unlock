# Release metadata and gate audit

## Objective

Audit the active Build Sequence 1 release metadata, verification matrix,
readiness record, official asset references, and strict release gate without
moving the `v1.0.0` tag or changing the unpublished Draft.

## Confirmed decisions

- The candidate identity remains Semantic Version `1.0.0`, Publish Date
  `20260803` in `Asia/Shanghai`, Build Sequence `1`, tag `v1.0.0`, and source
  commit `fbe105034fcb366383617cbed32df0beac346be7`.
- The official workflow identity remains run `30816143097`; the active matrix
  records exactly five asset names, SHA-256 values, and attestation reference
  `38573746`.
- Historical Build Sequence 0 abandonment records and the Windows lifecycle
  `Fail` record remain unchanged. No status was promoted without direct
  target evidence.
- The Draft must remain unpublished. No authenticated GitHub CLI session was
  available for a new release-state, attestation, or security-settings query.

## Findings

The active matrix has three required `Pass` gates: clean tracked-source audit,
official same-commit build, and exact assets/checksums/SBOM/provenance. Eight
required gates still block Stable Publish: five `Source` rows (canonical
metadata, automated contract tests, localization/update seam, and the two
unsupported-platform gates), macOS Tahoe lifecycle `Pending`, the retained
Windows 11 25H2 lifecycle `Fail`, and remote repository security `Pending`.
The two advisory-range rows remain intentionally `Untested` and are not
required for Stable.

The checked-in Release Metadata projections agree with `release/release.json`.
The strict checker reports the expected blockers and additionally reports a
missing official-assets directory when `--require-releasable` is run without
the downloaded five-file Draft asset directory. This is expected and does not
change the matrix.

## Changed files

- Added this audit record only. Release metadata, matrix statuses, evidence,
  tags, and Draft state were not modified.

## Verification

- `python3 scripts/release_metadata.py --check-xcconfig release/ReleaseMetadata.xcconfig --check-msbuild-props release/ReleaseMetadata.props`
- `python3 -m unittest tests.release_metadata_tests tests.release_gate_tests -v` (25 tests passed)
- `python3 scripts/audit_source_tree.py --tracked` (391 paths passed)
- `python3 scripts/check_release_gate.py` (expected non-releasable result)
- `python3 scripts/check_release_gate.py --require-releasable` (expected blockers,
  including missing local official-assets directory)
- `v1.0.0^{commit}` resolves to `fbe105034fcb366383617cbed32df0beac346be7`.

## Remaining work

- Complete exact Draft DMG acceptance on macOS Tahoe 26 arm64 and create a
  current-candidate Pass Evidence Record if every required branch passes.
- Complete exact Draft Setup acceptance on Windows 11 25H2 x64, retaining the
  historical Fail and linking it from any replacement Pass record.
- Have an authenticated repository owner configure and evidence the required
  GitHub security settings.
- From a clean verification checkout with the exact five downloaded assets,
  rerun the strict gate; publish only after every required row is `Pass` and
  the Asia/Shanghai Publish Date is current.

## Next entry point

Resume with real-host exact-Draft acceptance. Do not rewrite historical
evidence or modify the canonical tag while these gates remain open.
