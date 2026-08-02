---
status: superseded by ADR-0025
---

# Import the legacy macOS password once

When the macOS Settings File is absent, its storage adapter may import the existing `password.txt` into a default shared Settings record exactly once, without modifying or deleting the legacy file. Once `settings.ini` exists it is the only authoritative source and the legacy file is not read, preventing fallback from overwriting newer settings while leaving deletion to an explicit future user action.
