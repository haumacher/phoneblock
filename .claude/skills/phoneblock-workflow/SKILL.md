---
name: phoneblock-workflow
description: Implement a new idea directly and interactively with the user — from the idea in the chat to a pushed branch with a tested pull request, merged to master only once the user agrees. Use when the user describes a feature, change or bug in the conversation that is not a planned GitHub ticket. Also holds the shared working method (agent briefs, probe review, verification gate, run loops, commit style) that implement-tickets builds on.
---

# From an idea to a pull request

For ideas that come up in the conversation and are implemented right away, with the user present.
For the issue tracker there are two other skills: `triage-tickets` (agree on plans for open issues)
and `implement-tickets` (work off the agreed ones).

Build facts and conventions are in the root `CLAUDE.md` and in the `CLAUDE.md` of the component you
touch; read them first. Details are in files next to this one, to be read when needed:

- `agents.md` — briefs, parallel work, worktrees, stalled agents, crash recovery
- `testing.md` — reproducing, probe review with the known traps, the gate, the run loops, the rig
- `releasing.md` — what makes a release ready; releasing itself is the user's action

## What you may do

**Without asking:** create a branch, implement, commit, push, open and update the pull request,
and create, comment, label or update issues that belong to this work.

**Only when the user agrees: merge to `master`.** Neither a green gate nor approval of the idea or
of an earlier merge counts. A question from the user about the change is not agreement either:
answer it and wait.

## The loop

1. **Understand the idea.** Look at the code first, then restate the design in a few lines. If it
   is clear, start. Ask only about what is really open, with a recommendation. Don't add
   requirements the user didn't state; if one seems necessary, ask. A large feature gets a design
   document in `docs/plans/` first.
2. **Branch.** The workspace must be clean; if it isn't, say what is there and ask. After
   `git fetch origin`, branch by topic (`dongle-<topic>`, `fix-<topic>`; `issue-<n>-<topic>` if
   there is an issue) from where the change will ship, usually `origin/master`; for the exception
   see *Dongle Release Branches* in `CLAUDE.md`.
3. **Reproduce** a bug before fixing it (`testing.md`).
4. **Implement.** Do it yourself if it is manageable. Delegate large or independent packages
   (`agents.md`). Tests, translations, API spec and release notes are part of the change.
5. **Probe** (`testing.md`): one more test that combines the change with existing features.
6. **Gate** (`testing.md`): every toolchain the change touches is green.
7. **Commit, push, open the PR** (below), without asking.
8. **Show it:** PR link, commit hash, what was tested where, what is missing, and what the user
   can try. Run the component if that helps. Then ask whether to merge.
9. **Iterate.** Feedback goes onto the same branch: change, gate, push, report. Repeat as often as
   needed.
10. **Merge once the user agrees.** If `origin/master` has moved, merge it into the branch and rerun
    the gate first. Then `gh pr merge <pr> --merge --delete-branch`, update `master`, and report
    the merge commit. If an issue's reporter has to hear about the release, close the issue with
    the label `release-pending`.

Whatever is deferred becomes an issue or a comment on one, so nothing gets lost with the session.

## Commits and pull requests

- **Commit:** component prefix and imperative title (`Dongle: …`, `CardDAV: …`), then why, and how
  it works now. Generated files go into the same commit as their source. Agents don't commit; you
  do, after the review.
- **PR:** the problem in one paragraph, the rule or design in one sentence, the behavior as
  bullets, and a **Tested** paragraph saying what ran where. `Closes #<n>` if there is an issue.
- **Language:** commits and PRs in English, issue comments in the issue's language.
- **Release notes:** a user-visible change adds a short entry to the upcoming version: server
  `release-notes/<version>.md`, dongle `phoneblock-dongle/firmware/release-notes/<version>.md`,
  mobile `fastlane/metadata/android/en-US/changelogs/<versionCode>.txt`. What users notice, no
  analysis.

## Doctrines (for every change, brief and review)

- **The server talks to a fleet it cannot update.** Dongles run months-old firmware, mobile apps
  are updated at the store's pace, Fritz!Boxes sync CardDAV on their own schedule. Every API
  response, blocklist format (text and binary), CardDAV rendering and auth flow is a persisted
  contract: additive changes only, old readers keep working, and a test loads a fixture written
  by the older build. In-build round-trips prove nothing across builds.
- **German is the single source for every user-facing string**: `de/` templates,
  `Messages_de.properties`, `app_de.arb`, `firmware/i18n/l10n/*_de.arb`, `announcement-<lang>.txt`
  next to its audio. Everything else is generated by the DeepL pipelines and never hand-edited.
  Inline text goes into the template; a `Messages` key only for titles, servlet strings and
  attribute values (CLAUDE.md has the decision rule).
- **The schema is migrated, never edited in place**: a new `db-migration-XX.sql`, the final state
  in `db-schema.sql`, the `PROPERTIES` version bump, the execution in `DB.java`. All timestamps
  are Unix milliseconds; all numbers are normalized with the international prefix.
- **The OpenAPI spec is part of the endpoint.** `phoneblock.json` changes in the same commit as
  the servlet; JNDI properties change together with `JNDI-CONFIGURATION.md`.
- **Dongle memory safety is by construction**: `strbuf.h` for multi-step appends, bounded single
  writes otherwise, poisoned APIs stay poisoned; intervals above a couple of minutes go through
  `ticks_util.h`; WARN/ERROR lines are user-visible, so nothing recurring every few seconds may
  log at WARN. The firmware carries **no per-language payload** and no die-temperature readout on
  the PICO-D4 — don't re-add either.
- **Dongle fixes ship release-branch-first** (CLAUDE.md): fix on `dongle-X.Y.x`, forward-merge to
  `master`; features start from the branch they ship on.
- **No real PII anywhere durable**: not in tests, fixtures, commit messages, design docs, issue
  comments or this skill. Emails become `<email>`, numbers become synthetic `030…` sequences,
  UUIDs become `device-A`.
- **Reuse the real path.** A diagnostic or "test" affordance exercises the production code
  (shared builder, same mail, same ring), never a special variant; the test for a change lands in
  the same PR, never a follow-up.
- **Refusals speak**: no route may decline silently; the web UI, the app and the dongle panel
  show the reason.
- **Everything generic**: issues are exercises of general mechanisms — if a fix is shaped like the
  bug report, it isn't done.
- **Decisions live in `docs/plans/`, issues and commit messages.** A design doc for anything
  non-trivial, the commit message as the as-built note, the issue comment as the rationale;
  deliberate cuts become issues, never silence.

## Working with this user

They are an expert (Java, software architecture) and the project's author, running the
production service and testing continuously on their own dongle and Fritz!Box. Their bug reports
come as dongle log-panel excerpts, Fritz!Box screenshots, SIP traces or pasted JSON — embed them
verbatim as regressions after scrubbing PII. Their feature sketches are usually complete designs —
restate the design back crisply, adopt it, credit it in the commit message. They dislike
over-engineering and special-case paths; when unsure, do the smaller thing. They answer in German
or English; match the issue's language in GitHub, keep commit messages and PRs in English. When
they overrule a recorded decision, the reversal is documented in the issue or design doc, not
litigated. Answer their questions with the mechanism, then the plan, then queue position. Run
notices always include the commit hash, the PR link and what to try; hardware claims come with
the measurement that backs them, never from a single noisy sample.
