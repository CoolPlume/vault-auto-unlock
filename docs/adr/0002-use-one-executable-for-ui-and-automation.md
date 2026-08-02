# Use one executable for UI and automation

Clarification: ADR-0037 reaffirms one first-party GUI-subsystem executable entry point on Windows; this does not require single-file delivery because its self-contained Windows App SDK dependencies ship beside it.

The Windows build will ship one GUI-subsystem executable for the Management Window, Resident Mode, and command-driven automation, so interactive and background launches never flash a console window. Launching it without arguments opens the Management Window, while explicit commands such as `autounlock`, `probe`, and `test` retain non-interactive behavior through exit codes and the Last Result. The `setup` command opens the Management Window at password management rather than reading from a console. This centralizes launch routing and Settings File discovery at the cost of changing the former no-argument and console-setup behavior.
