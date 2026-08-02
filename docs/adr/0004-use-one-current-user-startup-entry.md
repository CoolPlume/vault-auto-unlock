# Use one current-user startup entry

Login Unlock and Resident Startup will share one current-user Windows Run entry that launches the executable in `startup` mode. The process reads both independent settings and performs the selected behaviors, including any configured unlock delay. This replaces scheduled tasks and their fallback logic, avoids administrator requirements, and gives the Management Window one registration state to inspect and repair.

Under ADR-0037, the WinUI revision remains portable and run in place: delivery is one unpackaged, self-contained, complete directory whose startup registration and Settings File paths refer to that directory. A formal installer and its install, update, repair, and uninstall lifecycle are deferred to a separate decision.
