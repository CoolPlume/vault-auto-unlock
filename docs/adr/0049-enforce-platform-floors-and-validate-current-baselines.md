# Enforce Platform Floors and Validate Current Baselines

Status: accepted

The arm64 macOS application uses macOS 15 Sequoia as its Deployment Floor and exactly macOS 26 Tahoe as its Validated macOS Baseline. Versions below macOS 15 encounter the Unsupported Platform Gate. Every version at or above macOS 15 other than macOS 26, whether below or above the baseline, may continue only after a non-blocking Compatibility Advisory that states it is untested and not guaranteed compatible. Only macOS 26 receives no version advisory, and it remains the required release acceptance host unless a later decision changes the baseline.

The x64 Windows installer and application use Windows 10 22H2 build 19045 as their Deployment Floor and Windows 11 25H2 build 26200 or later within that named release as their Validated Windows Baseline. Builds below 19045 encounter the Unsupported Platform Gate. Every other supported Windows release/build family, whether below or above the baseline, may continue only after the same non-blocking untested-compatibility advisory. Only Windows 11 25H2 build 26200 or later receives no version advisory, and it remains the required release acceptance host unless a later decision changes the baseline. The installer and application both enforce the Windows gate so copying the installed payload cannot bypass it.

The Management Window presents a Compatibility Advisory once per process; an explicitly invoked CLI writes it to standard error. Login Unlock and Resident Startup remain silent, and a later Manual Open may present the advisory. Advisory-range systems are deliberately Untested and do not block an Atomic Stable Release. Unsupported systems are rejected before product operations and return a stable unsupported-system result rather than being recorded as compatibility failures.

This decision fully supersedes ADR-0041 and ADR-0018's platform-version rules. It supersedes ADR-0038's rule that every earlier Windows version may continue, while retaining Windows 11 25H2 as the validated host and retaining its separation between a Compatibility Advisory and an operation result.
