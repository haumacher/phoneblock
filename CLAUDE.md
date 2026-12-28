# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

PhoneBlock is a community-driven spam call blocking system for Fritz!Box routers and mobile phones. It provides several main components:

1. **Web Application** (`phoneblock/`) - Central web service for managing spam phone numbers
2. **Answer Bot** (`phoneblock-ab/`) - SIP-based answering machine that engages spam callers
3. **Mobile App** (`phoneblock_mobile/`) - Android/Flutter app for call screening on mobile devices
4. **Accounting Tool** (`phoneblock-accounting/`) - Command-line tool for importing contribution data from bank CSV exports

The system uses a community-maintained database where users report spam numbers, which are then shared with all PhoneBlock users through downloadable blocklists, CardDAV integration, or real-time API queries.

## Development Commands

### Maven (Java Backend)

**Build entire project:**
```bash
mvn clean install
```

**Build a single module:**
```bash
mvn -B -pl phoneblock -DskipTests install >/tmp/pb-build.log 2>&1
tail -3 /tmp/pb-build.log
grep -E '\[ERROR\]' /tmp/pb-build.log | head -20
```
Output goes to a log file; the terminal sees only the final `BUILD SUCCESS`/`BUILD FAILURE` line plus any `[ERROR]` lines. `-B` (batch mode) disables ANSI colors so `grep` matches plain `[ERROR]` text. `install` (not `compile`) so dependent modules pick up the result. Add `-am` the first time, or after a sibling module changed, to also build/install dependencies.

**Do not wrap the build in `&& ... || { ... }`.** The Bash allowlist in `.claude/settings.json` matches command prefixes — a brace-wrapped fallback group is treated as a separate command and trips the permission check, even when the mvn invocation itself is allowed. Three sequential commands (run, `tail`, `grep`) carry the same information without the prompt.

**Run web application locally (Jetty):**
```bash
cd phoneblock
mvn jetty:run
```
Access at: http://localhost:8080/phoneblock

**Run tests:**
```bash
mvn test
```

**Run single test:**
```bash
mvn test -Dtest=YourTestClass
```

**Security vulnerability check:**
```bash
mvn dependency-check:check
```

**Update dependencies:**
```bash
mvn versions:use-latest-releases versions:update-properties -DgenerateBackupPoms=false
```

**Release and deploy the server:**
```bash
phoneblock/bin/release.sh                                  # release:prepare → tag → GitHub Actions builds the WAR
ssh -t phoneblock.net sudo pb-deploy <version> pb-test     # fetch from the GitHub release, stop the context, back up DB + WAR, exchange, follow the log
ssh -t phoneblock.net sudo pb-deploy <version> phoneblock
phoneblock/bin/deploy-test.sh                              # snapshot of the working tree → pb-test via pb-deploy --war
```
Both scripts build the answerbot UI through `phoneblock/bin/build-answerbot-ui.sh`, which requires the
Flutter version pinned in `server-release.yml` and runs `pub get --enforce-lockfile`: another SDK would
rewrite `phoneblock_answerbot_ui/pubspec.lock`, and the dirty tree breaks `release:prepare`.
`.github/workflows/server-release.yml` builds the answerbot UI and the WAR for every tag `X.Y.Z` and
attaches `phoneblock-<version>.war` plus its SHA-256 to the GitHub release. `phoneblock/bin/pb-deploy`
runs on the server (install once to `/usr/local/bin`, settings in `/etc/phoneblock/pb-deploy.conf`,
see `pb-deploy.conf.template`, needs a manager user with the `manager-script` role). Only the one
context is stopped through the Tomcat manager; the exchanged WAR is redeployed by Tomcat's
autoDeploy, and the script then follows the context's log until Ctrl-C (`--no-tail` for scripts).
`pb-deploy --rollback <context> [--with-db]` restores the previous state. The latest three backups
per context stay (`BACKUP_KEEP`), and without enough disk space nothing is stopped (`MIN_FREE_MB`). The context is never
undeployed, because that would delete its descriptor with the JNDI settings.

### Answer Bot

**Build standalone JAR:**
```bash
cd phoneblock-ab
mvn clean package
```
Creates `phoneblock-ab-*-jar-with-dependencies.jar` in target/

**Run locally:**
```bash
java -jar phoneblock-ab/target/phoneblock-ab-*-jar-with-dependencies.jar -f ~/.phoneblock
```
Requires `.phoneblock` configuration file (see `phoneblock-ab/.phoneblock.template`)

**Build Docker image** (from the repository root; the JAR is built inside Docker, no JDK needed).
**Retired:** the Java image `phoneblock/answerbot` is no longer maintained; its successor is
`phoneblock/answerbot2` (dongle firmware Linux build, `.github/workflows/dongle-linux.yml`,
see `phoneblock-dongle/docker/README.md`). Point users there, never to `phoneblock/answerbot`.
```bash
docker build -f phoneblock-ab/Dockerfile -t phoneblock/answerbot .
```

### Accounting Tool

**Build standalone JAR:**
```bash
cd phoneblock-accounting
mvn clean package
```
Creates `phoneblock-accounting-*-jar-with-dependencies.jar` in target/

**Run locally:**
```bash
java -jar phoneblock-accounting/target/phoneblock-accounting-*-jar-with-dependencies.jar <csv-file>
```
Imports contribution data from CSV bank exports for accounting purposes.

### Watchdog (phoneblock-watchdog/)

Go program that blocks IPs not solving the access challenge (Apache log → ufw). Released as Debian
packages (amd64/arm64/armhf) by `.github/workflows/watchdog-release.yml` on a tag
`watchdog-vX.Y.Z`; installation and settings (`/etc/default/phoneblock-watchdog`) in
`phoneblock-watchdog/README.md`. Local package: `phoneblock-watchdog/debian/build-deb.sh <version> <arch>`.

### Flutter Applications

**Answer Bot UI:**
```bash
cd phoneblock_answerbot_ui
flutter pub get
flutter build web --base-href /phoneblock/ab/
```
Output: `build/web/` (embedded into WAR at build time)

**Mobile App:**
```bash
cd phoneblock_mobile
flutter pub get
flutter run                    # Debug mode
flutter build apk              # Release APK
flutter build appbundle        # Play Store bundle
flutter test
flutter analyze
```

### Fritz!Box Client (JavaScript)

```bash
cd phoneblock/fbclient
npm install
npx webpack
```

## Architecture

### Module Structure

- **phoneblock-shared/** - Common data models using msgbuf protocol definitions
- **phoneblock-ab/** - SIP answering bot implementation using mjSIP library
- **phoneblock-accounting/** - Command-line tool for importing contribution accounting data from CSV bank exports
- **phoneblock/** - Main web application (WAR deployment)
- **phoneblock_mobile/** - Flutter Android app
- **phoneblock_answerbot_ui/** - Flutter web UI for answer bot management
- **phoneblock-tools/** - Utility tools
- **phoneblock-watchdog/** - Monitoring service

### Web Application (phoneblock/)

**Technology Stack:**
- Java 17, Jakarta EE servlets
- MyBatis for SQL database access
- H2 database (file-based or in-memory)
- Thymeleaf templating
- Bulma CSS framework
- pac4j for OAuth (Google, Facebook)
- OpenAI GPT integration for comment summarization

**Key Packages:**
- `de.haumacher.phoneblock.app` - Main servlets and filters (login, search, settings)
- `de.haumacher.phoneblock.app.api` - REST API endpoints
- `de.haumacher.phoneblock.db` - Database layer (MyBatis mappers, schema migrations)
- `de.haumacher.phoneblock.carddav` - CardDAV server implementation for Fritz!Box integration
- `de.haumacher.phoneblock.ab` - Answer bot management servlets
- `de.haumacher.phoneblock.callreport` - Call log upload from Fritz!Box
- `de.haumacher.phoneblock.scheduler` - Background task scheduling
- `de.haumacher.phoneblock.mail` - Email sending (verification, notifications)

**Database:**
- Schema: `phoneblock/src/main/java/de/haumacher/phoneblock/db/db-schema.sql`
- Migrations: `db-migration-*.sql` (numbered sequentially)
- MyBatis XML mappers in `de/haumacher/phoneblock/db/*.xml`
- Main tables: NUMBERS (phone data), USERS, RATINGS, COMMENTS, SPAMREPORTS, BLOCKLIST

**Configuration:**
- All deployment-specific settings (database, SMTP, OAuth, donation bank account, ...) are read at
  runtime via JNDI or system properties, see JNDI-CONFIGURATION.md. The WAR contains nothing
  environment-specific: one build serves `/phoneblock`, `/pb-test` and local Jetty.
- Local development: `phoneblock/bin/setup-local.sh` creates `src/test/jetty/jetty-env.xml` from
  its template (git-ignored); `mvn jetty:run` reads it.

**Web UI:**
- Static assets: `src/main/webapp/assets/`
- Thymeleaf templates: `src/main/webapp/WEB-INF/templates/`
- Embedded Flutter app at `/ab` (from phoneblock_answerbot_ui)

### Answer Bot (phoneblock-ab/)

**SIP-based answering machine** that:
1. Registers as VoIP phone with Fritz!Box
2. Answers calls from numbers on blocklist
3. Engages callers in automated conversation using pre-recorded audio
4. Records conversations (optional)
5. Reports call statistics back to PhoneBlock

**Audio Conversation System:**
- Audio files stored in `conversation/` subdirectories
- Dialog phases: hello → waiting → question → still-there → (loop)
- Supports PCMA and PCMA-WB codecs
- Voice activity detection to respond to caller pauses
- Audio files prepared using `bin/convert-audio.sh`

**Configuration:**
- `.phoneblock` file with SIP credentials, registrar, audio paths
- See `.phoneblock.template` for all options
- Key settings: via-addr, host-port, sip-user, sip-passwd, conversation directory

**Integration:**
- Queries PhoneBlock API to check if number is spam
- Uses bearer token authentication
- Can be run standalone or via Docker

### Mobile App (phoneblock_mobile/)

**Android call screening app** using Flutter:
- Intercepts incoming calls via CallScreeningService
- Queries PhoneBlock API with SHA-1 hashed numbers
- Blocks calls based on configurable vote threshold
- Maintains local call history in SQLite
- OAuth login flow via deep linking

**Key Files:**
- `lib/main.dart` - UI, routing, OAuth handling
- `lib/state.dart` - Data models (jsontool)
- `lib/storage.dart` - SQLite database
- `android/.../MainActivity.java` - MethodChannel bridge
- `android/.../CallChecker.java` - CallScreeningService

**Build Requirements:**
- `key.properties` file for release signing (not in repo)
- Android SDK API 24+

### Shared Code (phoneblock-shared/)

Protocol buffer-like message definitions using msgbuf framework. Generated Java classes for API communication between modules.

## API Integration

**API Documentation:**
- OpenAPI 3.0 specification: `phoneblock/src/main/webapp/api/phoneblock.json`
- Accessible at: https://phoneblock.net/phoneblock/api/phoneblock.json
- When modifying API endpoints, update the OpenAPI specification to keep documentation current

**Base URL:** https://phoneblock.net/phoneblock/api/

**Key Endpoints:**
- `GET /num/{phone}?format=json` - Query spam status
- `POST /rate` - Submit spam rating
- `GET /blocklist` - Download blocklist with incremental sync support
  - Full sync: max once per month
  - Incremental sync (`?since=version`): max once per day

**Authentication:**
- Bearer token in Authorization header
- Tokens created in settings UI

## Development Workflow

### Working method

The method is the personal skills `dev-workflow`, `triage-tickets`, `implement-tickets`,
`spec-round` and `cleanup-workspace` (`~/.claude/skills/`); the repository keeps only the skills of
its own tools (`diag-tuning`, `dongle-crash-analysis`). What the method takes from this project:

- **Pull-request mode**: branch (`issue-<n>-<topic>`, `dongle-<topic>`, `fix-<topic>`) from where
  the change ships, PR, `gh pr merge --merge --delete-branch` on your own once review and gate are
  green. Commit titles carry the component prefix (`Dongle: …`, `CardDAV: …`).
- **Queue**: the issues of `haumacher/phoneblock`; labels `ready-for-impl`, `release-pending`,
  `postponed`, `feedback-required`, plus component and kind labels.
- **Gate**, every toolchain the change touches: `mvn -B clean install >/tmp/pb-build.log 2>&1`
  (it needs `phoneblock/bin/build-answerbot-ui.sh` first; the answerbot builds only as
  `-pl phoneblock-shared,phoneblock-ab` or with `-am`); `flutter analyze && flutter test` in the
  app that changed; `make test IDF_PATH=~/tools/esp/esp-idf` in `phoneblock-dongle/firmware/test`
  and the firmware builds for esp32, esp32c3 and esp32s3. A changed German source has its
  generated siblings in the same commit.
- **Workspaces** `../pb-1`, `pb-2`, `pb-3` belong to the sessions started in them and are parked
  on their same-named branches. Prepare your own, and every temporary worktree, with the skill
  `setup-workspace` and `phoneblock/bin/setup-local.sh`.
- **The dongle test devices** are shared; their addresses and the only number allowed for spam tests
  are in `~/.config/phoneblock/test-devices` (not in the repository). How to flash and test:
  `phoneblock-dongle/firmware/CLAUDE.md`, "Testing on a device". **pb-test** reads live data (`phoneblock/bin/deploy-test.sh`).
- **Releases are the owner's action** (signing key, deploy, store keystore): make them ready. A
  user-visible change adds a line to the upcoming notes (`release-notes/<version>.md`,
  `phoneblock-dongle/firmware/release-notes/<version>.md`, the fastlane changelog of the app).
- **Never loosen the Content-Security-Policy** (`ContentSecurityPolicyFilter`), not even for one
  path. Change the code that violates it (external file, same-origin URL); a change of the policy is
  only ever a question to the owner.
- **Whoever changes a German text runs its translation** before the commit and commits all generated
  languages with it. No build does it later: the translation needs the opt-in profile `with-deepl`.
  Check in `git status` that the other languages changed.
- The server talks to a fleet it cannot update (dongles, apps, Fritz!Boxes): every API response,
  blocklist format, CardDAV rendering and auth flow changes additively only.

### Dongle Release Branches

The dongle firmware ships on its own cadence (`dongle-1.3.x`, `dongle-1.4.x`, …)
while server-side work keeps landing on `master`. To keep release ports from
becoming merge battles, follow the **release-branch-first** rule:

1. **Create the release branch at the rc tag immediately.** When
   `dongle-vX.Y.0-rc1` is tagged, branch `dongle-X.Y.x` off it right away —
   don't reconstruct it later from `master`.
2. **Fix on the release branch, forward-merge to `master`.** Dongle fixes for
   the release go onto `dongle-X.Y.x` first, then get merged *into* `master`.
   Never the reverse — cherry-picking *from* `master` back onto the release
   branch is what causes the pain (see below).
3. **Branch features from where they'll ship.** A `dongle-*` feature branch
   destined for X.Y must start from `dongle-X.Y.x` (or the rc tag), not from
   `master`. Otherwise it silently builds on whatever else landed on `master`
   (e.g. the binary-blocklist rework) and drags that in on every port.

**Why this matters:** `master` carries both server and firmware work. If a
firmware feature was branched off `master` *after* an unrelated change (e.g.
the binary blocklist), its commits are interleaved with that change in shared
files (`scheduler.c`, `web.c`, `CMakeLists.txt`). Cherry-picking such commits
onto an rc tag that predates the unrelated change forces a 3-way merge that
mixes both features — you then have to hand-separate the wanted feature from
the dragged-in one, conflict by conflict.

**When you must port after the fact** (the situation that produced
`dongle-1.4.x`): enable `git config rerere.enabled true` first. The conflict
resolution recorded on the first conflicting commit is replayed automatically
when the next commit hits the same spot (e.g. repeated `scheduler.c`
collisions), instead of re-resolving by hand each time. Resolve by keeping the
rc baseline plus only the target feature's hunks, dropping every reference to
the unrelated change, then validate with a full `idf.py build` **and** the host
test suite (`cd phoneblock-dongle/firmware/test && make test`) before pushing.

### Dongle Firmware: Building Strings Safely

**Never assemble a string with a running `snprintf` offset** — i.e. avoid
`n += snprintf(buf + n, cap - n, ...)`. `snprintf` returns the length it
*would* have written, so an over-long field pushes `n` past the buffer; the
next call then gets a negative `cap - n` (a huge `size_t`) and overruns the
allocation. This is exactly the heap-corruption bug fixed in the SIP response
builder.

For any **multi-step append**, use the bounded builder in
`phoneblock-dongle/firmware/main/strbuf.h`:

```c
strbuf_t sb = sb_init(buf, sizeof(buf));
sb_appendf(&sb, "REGISTER %s SIP/2.0\r\n", uri);
sb_appendf(&sb, "Call-ID: %s\r\n", call_id);
if (sb.truncated) { /* all-or-nothing: drop the message */ }
int len = sb.len;                 // bytes written; buf is NUL-terminated
```

`sb_appendf()` never advances past the buffer (memory-safe by construction,
however long the inputs) and records `sb.truncated`. Callers for whom a
partial result is invalid (SIP messages — a dropped header is malformed, and
on TCP a missing Content-Length mis-frames) check `sb.truncated` and send
nothing; callers for whom a clamped result is fine (URLs, log lines) ignore it.

A single bounded write — `snprintf(dst, sizeof dst, ...)` with the result
checked or intentionally ignored — is fine; only the accumulator pattern is
banned. `sprintf`/`vsprintf`/`strcat`/`gets` are hard-banned at compile time
via `main/banned_apis.h` (included last in every `.c`); using one is a
"poisoned" compile error that points you here.

### Database Migrations

When adding schema changes:
1. Create new `db-migration-XX.sql` file (increment number)
2. Update `db-schema.sql` with final state
3. Update `PROPERTIES` table version number
4. Add migration execution in `DB.java`

### Adding New Servlets

1. Create servlet class extending `HttpServlet` in appropriate package
2. Add `@WebServlet` annotation or configure in web.xml
3. Use `DBService.getInstance()` for database access
4. Follow existing patterns for session management and authentication

**Error Reporting:**
- **Never use `resp.sendError()` for non-GET requests** - The error response triggers the default error servlet which only accepts GET, causing HTTP 405 errors
- **Use `ServletUtil.sendMessage(resp, statusCode, message)` instead** - Sets status code and writes error message directly to response body
- Example: Replace `resp.sendError(SC_NOT_FOUND, "User not found")` with `ServletUtil.sendMessage(resp, SC_NOT_FOUND, "User not found")`

### Message Protocol Changes

When modifying `phoneblock-shared/`:
1. Edit the `.proto` files (e.g. `phoneblock-shared/src/main/java/de/haumacher/phoneblock/app/api/model/api.proto`; the generated classes live next to them)
2. Run `mvn -B -pl phoneblock-shared process-sources` to regenerate Java classes (the msgbuf goal is bound to `process-sources`; `generate-sources` stops before it)
3. Rebuild dependent modules

### Audio Conversation Updates

1. Record audio files (WAV format recommended initially)
2. Place in appropriate `conversation/*/` directory
3. Run `bin/convert-audio.sh` to generate PCMA/PCMA-WB versions
4. Test with answer bot using test-prefix configuration

### Internationalization (I18N)

**IMPORTANT**: The `data-tx` attributes in HTML templates are auto-generated magic attributes that link translations across multiple language files.

**Source Language:**
- **Only edit `de/` (German) templates** - This is the ONLY source language file to edit
- **ALL other language directories are auto-generated** - Never edit them directly, including en-US (ar, da, el, en-US, es, fr, it, nb, nl, pl, sv, uk, zh-Hans, etc.)
- Translation tool automatically generates all other languages from de/ sources during build

**Running the translation** of the web and mail templates:

```bash
cd phoneblock
mvn -Pwith-deepl auto-translate:translate@translate-web-templates    # WEB-INF/templates
mvn -Pwith-deepl auto-translate:translate@translate-mail-templates   # mail/templates
```

Only new and changed units are sent to DeepL. To translate single units again (after a change of the
glossary `glossary/de-<lang>.tsv`, for example), set the checksum in their `data-tx` in the target
file to `00000000` and run it, for one language with `-Dtranslate.targetLangs=en-US`. Never delete the
target file for that: everything is translated anew and changes its wording.

**Page Title Translations:**
- When creating new pages, add page title keys to `phoneblock/src/main/java/Messages_de.properties`
- Format: `page.{page-name}.title=German Title Text`
- Example: `page.usage-search.title=Nach Nummern suchen - PhoneBlock Mobile`
- Used in template head: `<head th:replace="~{fragments/page :: head(title=#{page.usage-search.title})}"></head>`
- Without this entry, the page will fail to render with an error

Rules when modifying templates:
- **Never duplicate `data-tx` attributes** - Each unique text should have only one `data-tx` reference
- **Leave `data-tx` attributes alone when changing text content** - The I18N generation tool reassigns `data-tx` values automatically during build, no manual cleanup needed
- I18N generation tool automatically assigns `data-tx` values during build

Example - Adding conditional device name display:
```html
<!-- WRONG: Duplicated data-tx -->
<p th:if="${!#strings.isEmpty(label)}" data-tx="t0002">
    Link to <strong th:text="${label}">device</strong>
</p>
<p th:if="${#strings.isEmpty(label)}" data-tx="t0002">
    Link to your device
</p>

<!-- CORRECT: Omit data-tx on the new variant; build tool assigns a fresh id -->
<p th:if="${!#strings.isEmpty(label)}">
    Link to <strong th:text="${label}">device</strong>
</p>
<p th:if="${#strings.isEmpty(label)}" data-tx="t0002">
    Link to your device
</p>
```

**Where does new user-facing text belong?**

- **Default: inline German text in the `de/` template.** The HTML auto-translate tool regenerates all other locales. Use Thymeleaf expressions for dynamic values:
  ```html
  <p>Heute: <span th:text="${currentUserCount}">0</span> Nutzer insgesamt, <span th:text="${todayGrowth >= 0 ? '+' + todayGrowth : todayGrowth}">+0</span> seit gestern.</p>
  ```
  Do **not** invent a `Messages_*.properties` key for this.
- **Use `Messages_*.properties` only when the text is not template body text:** page titles referenced from fragment `th:replace` heads, strings produced from Java code (servlets, error messages), or values passed into templates via `th:text="#{...}"` attributes on elements that otherwise contain no translatable content. Every such key must be added to `Messages_de.properties` and then propagated with the `tl-maven-plugin` translate goal (see next section); never hand-write stubs in the other locale bundles.

### Server Messages Internationalization (Messages_*.properties)

Java `ResourceBundle` keys used by the web app live in `phoneblock/src/main/java/Messages_*.properties`.

- **Only edit `Messages_de.properties`** — it is the source of truth.
- **All other `Messages_<lang>.properties` files are auto-generated via DeepL** — never edit them directly.
- Translation runs automatically during the build (`process-resources`) via the `tl-maven-plugin`'s `translate-messages` execution — **but only when the `with-deepl` profile is active.** That profile is opt-in per developer (it needs a DeepL API key and the TopLogic Nexus, which are not in the repo); enable it locally in `~/.m2/settings.xml` with a `deepl` server holding the key plus `<activeProfiles>with-deepl</activeProfiles>`. With that in place, editing `Messages_de.properties` and rebuilding keeps all bundles in sync — no separate step. Eclipse launch: `phoneblock/bin/Translate PhoneBlock Resources.launch`.
- To translate explicitly without a full build:
  ```bash
  cd phoneblock
  mvn -Pwith-deepl com.top-logic:tl-maven-plugin:translate@translate-messages -N
  ```
- If you build **without** `with-deepl` enabled, the bundles are not regenerated — run the translation above before committing so all languages stay in sync (otherwise the runtime throws `MissingResourceException`).

### Mobile App Internationalization (phoneblock_mobile/)

> **STRICT RULES — VIOLATION WILL BREAK ALL TRANSLATIONS:**
>
> **FORBIDDEN — Do NOT touch these files, they are 100% auto-generated:**
> - `lib/l10n/app_en.arb`, `app_fr.arb`, `app_es.arb`, etc. — ALL `.arb` files except `app_de.arb`
> - `lib/l10n/app_localizations.dart` and ALL `app_localizations_*.dart` files
>
> **The ONLY file you may edit is `lib/l10n/app_de.arb`** (German source).

**Adding or changing a message — the ONLY correct flow:**
1. Edit strings in `lib/l10n/app_de.arb` only — no `x-translated`, the plugin adds it:
   ```json
   "myKey": "German text",
   "@myKey": {
     "description": "What this string is for"
   }
   ```
2. Run `./gradlew translateArb` from `phoneblock_mobile/` (translates via DeepL)
3. Run `flutter gen-l10n` from `phoneblock_mobile/` (regenerates Dart code)
4. Use in code: `AppLocalizations.of(context)!.myKey`

Run `translateArb` **twice**: up to plugin 1.1.5, new keys are appended in the first run and sorted
only in the second, which costs nothing. `phoneblock_mobile/gradlew` is a link to a file Flutter
generates; if it dangles, run a Gradle 8 from `~/.gradle/wrapper/dists/` (the system's Gradle is too
old).

**All three steps (edit, translate, gen-l10n) MUST be done together. Never commit with only step 1 done.**

**Wrong terminology in a generated language** (e.g. DeepL turning "Dongle" into "network card"):
fix it in the shared DeepL glossary `glossary/de-<lang>.tsv` (tab-separated German → target
term), used by the mobile app's and the dongle's `translateArb` (plugin
`de.haumacher.auto-translate-arb` 1.1.4, `glossaryDir`). Then force a re-translation of the
affected keys by setting their `x-translated` in the German ARB to a stale value (e.g.
`"00000000"`). A hand edit in a generated ARB survives only until its German source changes and
is then silently overwritten.

### Flutter `use_build_context_synchronously` Warnings

In `State` subclasses, the analyzer cannot link a `context.mounted` check to later `context` uses because each `context` access re-evaluates the `State.context` getter. To fix:

1. **Add `BuildContext context` as an explicit parameter** to async methods that use `context` after an `await`:
   ```dart
   // WRONG — analyzer can't track State.context across awaits:
   Future<void> doWork() async {
     var response = await sendRequest(...);
     if (!context.mounted) return;      // checks State.context
     showDialog(context: context, ...); // re-evaluates State.context — warning!
   }

   // CORRECT — same variable checked and used:
   Future<void> doWork(BuildContext context) async {
     var response = await sendRequest(...);
     if (!context.mounted) return;      // checks parameter
     showDialog(context: context, ...); // uses same parameter — no warning
   }
   ```

2. **Add `if (!context.mounted) return;`** after every `await` that introduces a new async gap (e.g. `Future.delayed`, `sendRequest`) before any subsequent `context` use.

3. **In `.then()` callbacks**, check `context.mounted` before using `context`:
   ```dart
   deleteBot(context, bot).then((value) {
     if (!context.mounted) return;
     Navigator.pop(context);
   });
   ```

## Configuration Files

**Required for local development:**
- `phoneblock/src/test/jetty/jetty-env.xml` - JNDI settings for the local Jetty (created by `phoneblock/bin/setup-local.sh`)
- `phoneblock-ab/.phoneblock` - Answer bot SIP and audio settings
- `phoneblock_mobile/android/key.properties` - Release signing (mobile only)

**Templates provided:**
- `.phoneblock.template` files in respective directories
- Copy and fill in actual values

**JNDI Configuration:**
- See [JNDI-CONFIGURATION.md](JNDI-CONFIGURATION.md) for comprehensive documentation of all JNDI configuration options for production deployments
- JNDI properties can be configured in Tomcat's `context.xml` or as system properties
- When adding new JNDI properties to any service, update JNDI-CONFIGURATION.md

## Testing

**Backend tests:**
```bash
mvn test
```

**Mobile tests:**
```bash
cd phoneblock_mobile
flutter test
flutter analyze
```

**Manual testing:**
- Web app: Run with `mvn jetty:run`, access http://localhost:8080/phoneblock
- Answer bot: Use `test-prefix` configuration to force bot response for specific numbers
- Mobile: Use Android emulator or device with debugging enabled

## Deployment

**Web application:**
- Builds to `phoneblock/target/phoneblock-*.war`; the WAR is environment-neutral (configuration via JNDI)
- Built by GitHub Actions for every release tag and attached to the GitHub release
- Deployed on phoneblock.net with `pb-deploy` (see *Release and deploy the server* above)
- Embeds the answer bot UI, which must be built first (`flutter build web --base-href /ab/`)

**Answer bot:**
- Standalone JAR or Docker image
- Requires network access to Fritz!Box registrar
- Port forwarding may be needed for remote deployments

**Mobile app:**
- APK for direct installation
- App Bundle for Google Play Store
- Requires signing with production keys

## Documentation

- **release-notes/** - Per-version release notes (one `<version>.md` per release, since 1.7.4); `release-notes/README.md` holds project-wide release info
- **INTEGRATIONS.md** - Third-party API integration guide
- **JNDI-CONFIGURATION.md** - JNDI configuration reference for all services
- **OpenAPI Spec** - `phoneblock/src/main/webapp/api/phoneblock.json`

## Notes

- Java compiler parameter names must be enabled for MyBatis (`maven.compiler.parameters=true`)
- IP2Location databases downloaded automatically during build
- Logging via slf4j → tinylog
- All timestamps stored as Unix milliseconds (long)
- Phone numbers normalized and stored with international prefix
