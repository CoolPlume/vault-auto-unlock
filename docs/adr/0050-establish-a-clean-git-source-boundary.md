# Establish a Clean Git Source Boundary

Status: accepted

The project uses a local Git Repository on `main` with one initial source baseline. The baseline tracks project source, tests, documentation, release configuration, workflows, and reviewable specifications, while excluding runtime data, credentials, generated and build output, machine-local tool state, local evidence, and personal paths. This boundary makes development and audit inputs reproducible without treating the local repository as an official release source; public repository identity, remote publication, tags, and release authorization remain separate decisions.
