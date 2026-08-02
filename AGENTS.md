## Agent skills

### Issue tracker

Issues and specs are tracked as local Markdown under `.scratch/<feature-slug>/`. See `docs/agents/issue-tracker.md`.

### Triage labels

Use the canonical labels `needs-triage`, `needs-info`, `ready-for-agent`, `ready-for-human`, and `wontfix`. See `docs/agents/triage-labels.md`.

### Domain docs

This is a single-context repo with `CONTEXT.md` at the root and ADRs under `docs/adr/`. See `docs/agents/domain.md`.

### Cross-device session records

For every session that makes a material decision, changes project files, or
leaves actionable follow-up, create or append
`docs/agent-sessions/YYYY-MM-DD-<topic>.md`. Use an additional time-stamped
section when continuing the same topic on the same day. Record the objective,
confirmed decisions, changed files, verification, remaining work, and the next
entry point. Never record passwords, tokens, Settings File contents, private
host/path details, or unredacted evidence. Purely conversational sessions with
no project-relevant outcome do not need a record.
