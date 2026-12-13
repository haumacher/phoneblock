---
name: implement-tickets
description: Implement every GitHub issue labeled ready-for-impl — take the agreed plan from the issue, dispatch one agent per ticket following phoneblock-workflow, probe-review, gate, PR and merge, then close the issue with the label release-pending; when the round is done, look for newly labeled tickets and start the next round. Use when the user says "implement the ready tickets", "work off the ready-for-impl queue" or similar.
---

# Implement the ready-for-impl tickets

The owner plans a ticket in the issue itself (a comment "Implementation plan" /
"Implementierungsplan" with base branch, behavior, where, tests, out of scope) and then
labels it `ready-for-impl`. This skill turns that queue into merged PRs. It is a driver
around **`phoneblock-workflow`** — load that skill first, with its `agents.md` and `testing.md`,
and follow it for everything not said here (briefs, concurrency, probe review, gate, house style,
run loops). **One difference:** there, every merge needs the user's approval. Here the agreed plan
is the approval, so you merge yourself unless the plan has an acceptance gate (§1).

## 1. Intake

```bash
gh issue list -R haumacher/phoneblock --label ready-for-impl --json number,title,labels
gh issue view <n> -R haumacher/phoneblock --json title,body,author,comments \
  --jq '"# "+.title+" ("+.author.login+")\n"+.body+([.comments[]|"\n--- "+.author.login+":\n"+.body]|join("\n"))'
```

`gh issue view --comments` fails with a Projects-classic GraphQL error; use the `--json`
form above.

For each ticket, read the **whole thread**, and the owner's latest plan comment wins over
earlier discussion and the reporter's wishes (e.g. "no PIN", "no undo"). Note from the plan:

- **Base branch** and component (server / dongle / mobile). Dongle features land in the
  upcoming `phoneblock-dongle/firmware/release-notes/<version>.md` (the unreleased one, even
  after rc tags, unless a `dongle-X.Y.x` branch exists); server features in the unreleased
  `release-notes/<version>.md`.
- **Prerequisites** ("start after #805, #846 are merged"): check them with
  `gh pr view <n> --json state`. A ticket whose prerequisite is open waits for the next round;
  a ticket in the same round that touches the same file (e.g. two dongle tickets both in
  `main/web/index.html`) is serialized after it.
- **Acceptance gates**: "Abnahme vor dem Merge" / "test on pb-test before merging" means open
  the PR but do **not** merge; tell the user what to test. The user may later say "merge" —
  then merge.
- **Out of scope** and decisions ("Decided: …") go verbatim into the brief.

Small mechanical tickets (an app registration: `CreateAuthTokenServlet` redirect,
`StatsController` agent label, `INTEGRATIONS.md`, one release-note line) are faster done
yourself than briefed.

## 2. Plan the round

Group by toolchain and file ownership (`agents.md`):

- One agent per ticket. The main tree takes one package; the parked worktrees
  `/home/haui/devel/pb-1`, `pb-2`, `pb-3` take the others (`git -C <wt> checkout -b
  issue-<n>-<topic> origin/master`; agents there use `mvn verify`, never `install`).
- Server and dongle tickets run in parallel naturally. Two server tickets in parallel only in
  separate worktrees and only if they don't both edit the same German source
  (`Messages_de.properties`, the same `de/` template) — both may add a bullet to the same
  release-notes file; that merges cleanly.
- Branch names: `issue-<n>-<short-topic>`.

Tell the user in two lines which tickets run where, then dispatch.

## 3. Briefs

Build each brief as `agents.md` says, plus:

- **Quote the plan comment verbatim** as "The agreed plan (by the project owner — implement
  it as written)", including its Tests and Out-of-scope sections; if it is German, keep it
  German.
- Name the worktree, the branch, and the FILE BOUNDARY ("never touch /home/haui/devel/<other
  trees>").
- Translations are the agent's job, in the same change: `Messages_de.properties` → the
  `tl-maven-plugin` translate goal; `de/` templates → the build with `with-deepl` (active by
  default on this machine); dongle `ui_de.arb` → `translateArb` with the cached Gradle 8.
  A term DeepL gets wrong (a product name, "Dongle") is fixed in `glossary/de-<lang>.tsv`.
- Things only the user can check (in-app step names, a real Fritz!Box, an iPhone) stay
  general in the change and are named in the report.
- Dongle: ask for the ESP32-C3 image size before/after; tell the agent not to flash.

## 4. Review, rig, gate

When an agent reports:

1. Read the diff of the hand-written files (not the generated locales).
2. **Probe** (`testing.md`): one test the agent never saw that composes the
   feature with something else — another dial prefix, another locale, two users sharing a
   cache, a format round-trip through the storage separator. Keep it as
   `Test<Feature>Probe` / `test_<feature>_probe.c` and wire it into the suite. If it fails,
   first check whether the probe uses the real code path (e.g. `DB.updateSettings` does not
   persist the language; the web UI uses `Users.setLang`).
3. Fix small defects yourself (misplaced javadoc, comment wording); send bigger ones back to
   the same agent via SendMessage.
4. **Dongle on the rig**: capture `/api/errors` and `/api/status` first, OTA the build for
   the rig's chip (`build-esp32s3/` for the T-Dongle-S3), wait for `uptime_s` to drop, run
   `scripts/dev-i18n-push.sh --host <ip> --langs "de en"` if UI strings changed, then
   exercise the feature (curl the API, Playwright for the page, `fake-call.py <bare number>`
   for calls, a tiny local HTTP receiver for webhooks). Restore every config you changed.
   Delete `.playwright-mcp/` before `git add`. Probe the rig IPs from the memory first;
   flash only reachable ones.
5. **Gate** on the tree you will merge (`testing.md`): if `origin/master` moved
   in a toolchain the change touches, merge it into the branch and rerun the gate there.

## 5. Commit, PR, merge

House style from `phoneblock-workflow`: commit message with the why and the as-built
mechanism; PR body with problem, rule, behavior bullets, **Tested** paragraph; `Closes #<n>`
(except for tickets that must stay open, see below). Merge with
`gh pr merge <pr> --merge --delete-branch` unless the plan has an acceptance gate. Deviations
from the plan (a separator, a dropped comma) are stated in the PR and in a short comment on
the issue, in the issue's language.

## 6. Final action per ticket: release-pending

Once a ticket's PR is merged:

```bash
gh issue edit <n> -R haumacher/phoneblock --add-label release-pending --remove-label ready-for-impl
gh issue close <n> -R haumacher/phoneblock --reason completed   # if "Closes #n" did not already
```

Close it even if the plan says "post here after the release" (e.g. an app registration that
becomes active with the release): the label is the reminder. After a release, the user or a
later session runs
`gh issue list -R haumacher/phoneblock --state closed --label release-pending`, informs each
reporter (for an issue opened by the owner from a discussion, the discussion's author), and
removes the label.

A ticket whose PR waits for an acceptance test keeps `ready-for-impl` until the user says
merge; then merge and apply this section.

## 7. Next round

After the last ticket of the round is merged (or parked behind an acceptance gate), run the
intake query again. The owner labels tickets while a round runs; anything new with
`ready-for-impl` that has no open PR yet starts the next round (§1). Repeat until the query
returns only tickets that are waiting (acceptance gate, unmet prerequisite).

Then park the worktrees (`git -C <wt> checkout <wt> && git -C <wt> reset --hard
origin/master`, delete the issue branches) and report to the user, per ticket:
PR link, merge commit, what was tested where (host tests, rig, Jetty), deviations from the
plan, and what the user should try. List the waiting tickets and why they wait.
