# Use Auditable Release Trust Gates

Status: superseded by ADR-0048

This historical decision gated each Platform Release Artifact on verifiable
publisher identity, locked or reproducible Release inputs, integrity metadata,
and a documented security-software scan matrix. Its rejection of packers,
obfuscation, self-modifying code, and undocumented privilege or injection
behavior remains useful context, but its Developer ID/notarization and
Authenticode requirements are superseded by ADR-0048's unsigned-artifact,
SHA-256, SBOM, provenance, and explicit-disclosure contract.
