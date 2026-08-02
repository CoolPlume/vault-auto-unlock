# Cross-Device Agent Session Records

Material Codex sessions are persisted under `docs/agent-sessions/` so another
device can resume from repository state instead of relying on chat history.

## When to write a record

Write or append a record when a session does at least one of the following:

- resolves a product, architecture, release, or evidence decision;
- changes project files;
- performs verification whose outcome affects later work;
- stops with actionable follow-up or an external/human boundary.

Do not create a record for a purely conversational exchange with no durable
project outcome.

## Naming and continuation

Use `docs/agent-sessions/YYYY-MM-DD-<topic>.md`. Continue the same topic on the
same day by appending a time-stamped section; do not create near-duplicate
files. A later date uses a new file and links back to the previous record.

## Required content

Each record states:

- objective and scope;
- confirmed decisions and rejected alternatives that matter later;
- files changed;
- verification run and its result;
- unresolved work, external authorization boundaries, and the next entry
  point.

Record epistemic status precisely. A local/static result remains `Source`; a
historical failure remains visible; an unexecuted check remains `Pending`.

## Redaction boundary

Never record passwords, tokens, Settings File contents, private keys, personal
identity, private host names, private paths, raw diagnostics, or unredacted
evidence. Use public-safe summaries and repository-relative paths.
