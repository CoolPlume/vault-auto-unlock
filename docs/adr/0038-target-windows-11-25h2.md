# Use Windows 11 25H2 as the validation baseline

Status: accepted

Full Windows acceptance is required only on Windows 11 25H2. An earlier Windows
release is not blocked solely because of its version: the application continues
normally after a non-blocking compatibility advisory, but that release remains
outside the verified compatibility matrix. This supersedes ADR-0018's hard
Windows minimum while leaving its macOS 15 minimum unchanged.

The Management Window presents the advisory once per process in a non-blocking
InfoBar, and an explicitly invoked CLI command writes it to standard error.
Login Unlock and Resident Startup remain silent, and the advisory never replaces
the Last Result or changes an operation's outcome or exit code.

Windows acceptance is performed on the current Windows 11 25H2 development
host; a clean VM or Windows Sandbox launch is not required. The build must still
produce and audit the complete self-contained directory, but host-only evidence
must identify installed prerequisites and must not be described as proof of
clean-machine independence.
