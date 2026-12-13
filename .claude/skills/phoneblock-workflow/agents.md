# Working with sub-agents

Read this before dispatching an agent. Used by `phoneblock-workflow` and `implement-tickets`.

## Briefs — what makes them work

Default to Opus for feature/bug packages; Sonnet only for genuinely mechanical chores
(translation re-runs, moving files). Run in background; you'll be notified. A brief that produces
a good delivery contains, in order:

- **Grounding**: "Read `CLAUDE.md` and `<component>/CLAUDE.md`. Study <the specific classes,
  the specific `.c`/`.h` pair, the specific host test or JUnit test that is the behavioral
  contract>." Name the module (`phoneblock`, `phoneblock-shared`, `phoneblock-ab`,
  `phoneblock-dongle/firmware`, `phoneblock_mobile`, `phoneblock_answerbot_ui`) and whether a
  `.proto` in `phoneblock-shared`, the DB schema, or the OpenAPI spec is in scope.
- **The task as design intent**, not implementation orders — with the load-bearing decisions
  made: what the server stores vs. what a client derives, what the API carries vs. what the
  dongle computes, what refuses with a visible reason vs. what heals silently. Quote the user's
  own words where they designed the feature; their design is usually better than your draft.
- **User fixtures embedded verbatim** as required regression tests: a dongle log-panel excerpt, a
  Fritz!Box configuration, a SIP trace, a JSON response — whatever the report contained, **with
  real phone numbers, emails and device UUIDs replaced by synthetic ones first**.
- **Explicit acceptance tests**, including exact values where computable (a normalized number, a
  blocklist entry count, a SIP response line). "write → read back → equal" belongs in every brief
  that touches a persisted or wire format.
- **The build discipline block** (the point is not wasting runs, not avoiding them):
  - Maven: the edit loop runs the **owning module only**, output to a log file as CLAUDE.md
    shows (`mvn -B -pl phoneblock -DskipTests install >/tmp/pb-build.log 2>&1`, then `tail`
    and `grep '\[ERROR\]'`). A change in `phoneblock-shared` needs `-am` or a prior `install`;
    a `.proto` change needs `mvn -B -pl phoneblock-shared process-sources` **before** any
    consumer compiles (the msgbuf goal binds to `process-sources`, not `generate-sources`). Never wrap the build in `&& ... || { ... }` (it trips the permission
    allowlist). The full `mvn -B clean install` runs once at the end before the report.
  - Flutter: the edit loop runs `flutter analyze` and the **targeted** test file; the full
    `flutter analyze && flutter test` runs at the end, in the app that changed.
  - Dongle: the edit loop is `make test` in `firmware/test` (add the new test to `BINS` in the
    Makefile) plus `idf.py build`; the esp32c3 and esp32s3 builds
    (`idf.py -B build-esp32c3 -DIDF_TARGET=esp32c3 -DSDKCONFIG=build-esp32c3/sdkconfig build`,
    same with `esp32s3`) run at the end. `source ~/tools/esp/esp-idf/export.sh` first.
  - A run whose inputs did not change is not repeated "to be sure". Batch independent lookups.
- **The standing rules block**: ALL existing tests green in every toolchain the change touches;
  **never hand-edit generated code** (msgbuf Java classes, `app_*.arb` except `app_de.arb`,
  `app_localizations*.dart`, every non-`de/` template directory, every `Messages_<lang>.properties`
  except `_de`) — edit the German source and run the pipeline; **the dongle string-builder rule**
  (`strbuf.h`, no `n += snprintf` accumulation; `sprintf`/`strcat` are poisoned); **servlets never
  `resp.sendError()` on non-GET** (`ServletUtil.sendMessage`); **an API change updates
  `phoneblock/src/main/webapp/api/phoneblock.json`**; **a schema change is a numbered migration**;
  do NOT commit; **nothing half-done — cut whole items only, refuse in-app with a visible reason,
  and report every cut**.
- **Ask for a report**: mechanism chosen and why, alternatives rejected, cuts, test count
  before/after per toolchain, and what was run on hardware if anything. The report is your
  review input; a vague report predicts a vague delivery.

**Reworks go back to the same agent** via SendMessage with the failing probe path and the demand:
*fix it generally, not to the probe*. If several rework rounds fail, question the architecture,
not the tests.

**Stalled agents are real.** If a background agent's transcript goes quiet: arm a Monitor on the
output file's mtime (10-minute quiet threshold, until-loop, not tail -f). **The tasks-dir output
path is a symlink — stat it with `-L`**, or the monitor reads the symlink's own never-changing
mtime and cries wolf in exact 600 s increments. Verify before acting on any event: a quiet
transcript with a busy `mvn`, `idf.py` or `gradle` process is a long build, not a stall. On
silence: nudge-resume via SendMessage ("Resume exactly where you left off: <last visible
step>"). If the transcript stays frozen after a resume, the agent is dead — take the remainder
over yourself; its uncommitted work is usually further along than the last message suggests
(`git status`, then run its tests before redoing anything).

**Crash recovery.** The crashed session's transcript is
`~/.claude/projects/<project-dir>/<session-id>.jsonl` (one project dir per worktree, e.g.
`-home-haui-devel-phoneblock`, `-home-haui-devel-pb-1`); its sub-agents' transcripts are
`<session-id>/subagents/agent-*.jsonl` beside it; `~/.claude/tasks/<session-id>/` holds the task
list. Pull the last `Agent` tool_use out of the session transcript with a short python filter —
that is the brief, verbatim — and the last tool calls out of the newest sub-agent transcript to see
where it died. The agent's uncommitted work is in the tree: `git status`, the owning module's
build, then **re-dispatch the same brief with a resume preamble** stating exactly what exists,
what compiles, and what is not started; never redo the work. A local Jetty does **not** survive a
crash (`ss -ltnp | grep 8080`; restart per `testing.md`). Check `gh issue list` immediately — reports filed
during the crash are untriaged.

## Concurrency — the rules

- **Never let two agents edit the same file.** When parallelizing, write an explicit FILE BOUNDARY
  paragraph into *both* briefs ("do not touch X, Y, Z; if you must, STOP and report").
- **Each generated-code source has one owner per round.** The `.proto` files in `phoneblock-shared`
  generate the Java model consumed by server, answerbot and tools; `app_de.arb` generates every
  other ARB and the Dart localizations; the `de/` templates and `Messages_de.properties`
  generate every other locale; `firmware/i18n/l10n/*_de.arb` generates the dongle packs. Whoever
  changes the source owns the regeneration and the compile fallout on every consumer; the other
  agent must not touch that source or rebuild its module mid-edit.
- **Concurrent Maven runs in one tree collide** on `target/` and on `~/.m2` installs of the same
  SNAPSHOT. Never run `mvn` in a tree an agent is mid-edit in; give a second agent its own
  worktree (see below) and have it use `mvn verify` (not `install`) so it cannot overwrite the main
  tree's installed artifacts.
- **Concurrent `idf.py` builds share `build/`** and the `sdkconfig`; two dongle agents need two
  trees. The esp32c3 build already uses its own `build-esp32c3/` directory, so one agent may run
  both targets.
- **The rig is a single device.** Only one agent flashes or injects calls at `http://answerbot`
  at a time, and never while the user is reading its log panel.
- A commit made while an agent has uncommitted work in the tree must be **selective**
  (`git add <files>`).

## Two agents at once — the worktree pattern

Parallel packages work when, and only when, they are physically separated:

- **Reuse the parked worktrees** `/home/haui/devel/pb-1`, `pb-2`, `pb-3` (each on its same-named
  throwaway branch at `origin/master`) before creating new ones: `git -C /home/haui/devel/pb-1
  checkout -b <branch> origin/master`. When a package is done, `cleanup-workspace` parks the
  directory again. Separate trees keep `target/`, `build/` and `build-esp32c3/` apart. The
  worktree agent uses `mvn verify`, never `install`, so it cannot overwrite the main tree's
  `~/.m2` artifacts; if it needs a changed shared module, it builds with `-am`.
- **Each generated-code source has one writer** (see above). If both packages need the same German
  source or the same `.proto`, serialize them.
- **Each worktree needs its own local config**: `phoneblock/src/test/jetty/jetty-env.xml` is
  git-ignored; `phoneblock/bin/setup-local.sh` creates it from the template.
- **Merging**: commit each branch yourself, open one PR per branch, and run the full gate
  (`testing.md`) on the merged tree before merging — generated code and build files are exactly
  where merges break. Who decides about the merge is up to the calling skill.
- After a merge, `git ls-files` the new directories the report names; a `.gitignore` rule
  (`target/`, `build/`, `build-esp32c3/`) can swallow a wrongly named source directory.
- **A session limit kills every running agent at once** (HTTP 429 mid-flight). Their uncommitted
  work is in the trees; when the limit resets, `SendMessage` each one "Resume exactly where you
  left off: <its last visible step, read from the transcript's last tool calls>" rather than
  re-dispatching. Make the stall monitor grep the transcript tail for "session limit" so the two
  cases are told apart.
