# Use One Canonical Installed macOS Bundle

Historical local-delivery rule (superseded for the public product by ADR-0047): the locally delivered application used the stable bundle identifier `com.ziruo.onepasswordautounlock` and ran from `/Applications/OnePasswordAutoUnlock.app`; build-cache bundles were disposable test artifacts and were not registered for Login Unlock, Resident Startup, or Accessibility authorization. A stable installed path and bundle identity reduced authorization churn for that milestone.

Historical scope: this identity and path apply only to the retired local-delivery form. ADR-0047 supersedes them for public distribution with the `com.ziruo.vaultautounlock` bundle identifier and `/Applications/Vault Auto Unlock.app`. The rule that disposable build outputs must not be registered for startup behavior or Accessibility authorization remains in force.
