# Protect Main and Keep Release Tags Immutable

Status: accepted

The future public repository `CoolPlume/vault-auto-unlock` will use short-lived branches merged through Pull Requests into a protected `main`; required checks and repository controls include the existing CI, Secret Scanning/Push Protection, Dependabot, and CodeQL, with force-push and branch deletion disabled. Commit and tag signing is deferred until key management is ready. Formal tags use `v<Semantic Version>` and are created only from an authorized official source commit; they are never moved or rewritten. The current local repository remains unbound and untagged, so this policy creates no remote state and does not turn the initial baseline into an official release.

There is one narrow pre-publication exception: after a public-safe Draft
Abandonment Record preserves the exact identity, hashes, provenance, and
authorization for an unpublished Draft, the owner may retire that Draft and
its candidate tag, then recreate the same semantic version and tag text for a
clean replacement candidate. This exception applies only before Stable
Publish; the old Draft and tag must be retired first, and no published tag,
Release, or asset may be moved, rewritten, or reused.
