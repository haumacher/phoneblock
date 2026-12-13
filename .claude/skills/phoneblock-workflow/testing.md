# Reproducing, probing, the gate, the run loops

Used by `phoneblock-workflow` and `implement-tickets`.

## Reproduce first

Know whether it is a real bug, an already fixed one, or your own probe error:

- **Server:** a JUnit test under `phoneblock/src/test` (the `db`, `app`, `carddav`, `dns`, `mail`
  test packages are the behavioral contract), or a `curl` against
  `https://phoneblock.net/pb-test/api/...` (the test deployment reads live data).
- **Dongle:** a host test in `phoneblock-dongle/firmware/test` (pure C, `make test`, runs in
  milliseconds), or a faked call on the rig.
- **Mobile:** a `flutter test` with the HTTP client injected.

## The probe review

After an implementation is done and before committing: **write a test its author never saw**,
composing the new feature with pre-existing features — a wildcard block next to a whitelist
entry, a number in national format from a non-German country, a SIP message at the buffer
limit, a blocklist incremental sync across a version gap, a Fritz!Box with two phonebooks, a
page rendered in a locale other than `de`. Good probes ask "is the mechanism general?" not
"does the happy path work?". Keep passing probes as permanent tests (`Test<Feature>Probe` in
Java, `test_<feature>.c` in the firmware suite, `<feature>_probe_test.dart` in Flutter).

**Expect your own probes to be wrong first.** The recurring traps — check these before blaming the
delivery:

- **Flutter widget tests cannot reach the network**: under `TestWidgetsFlutterBinding` every
  HttpClient request returns 400 and nothing is sent. Inject a fake client or test the widget
  below the fetch. `phoneblock_answerbot_ui/test/widget_test.dart` is the Flutter starter
  template (a counter smoke test against an app that has no counter) — a failure there is a
  known project defect, not your regression; say so explicitly.
- **A stale module install**: a test in `phoneblock` that behaves as if a `phoneblock-shared`
  change never happened is running against the old `~/.m2` artifact — rebuild with `-am` or
  `install` the shared module. **`mvn -pl phoneblock-ab` alone does not build** (even on a
  clean master): `module-info.java` fails with `module not found: de.haumacher.msgbuf` when
  the shared module comes from `~/.m2` instead of the reactor. Always build the answerbot as
  `-pl phoneblock-shared,phoneblock-ab` or with `-am`.
- **`mvn install` of the `phoneblock` module needs the Flutter answerbot UI built first**
  (`phoneblock/bin/build-answerbot-ui.sh`); without
  `build/web` the WAR step fails after all tests passed — that is the environment, not the
  change. Generated msgbuf classes drift by design after a `.proto` edit;
  a compile error there is the build telling you to regenerate, not a defect.
- **`MissingResourceException` at runtime** after adding a key to `Messages_de.properties`
  means the other bundles were not regenerated: the DeepL step only runs under the `with-deepl`
  profile (CLAUDE.md shows the explicit `tl-maven-plugin:translate` invocation). A new page
  without its `page.<name>.title` key fails to render for the same reason.
- **A new ARB key without `./gradlew translateArb` + `flutter gen-l10n`** compiles against a
  missing getter. The `gradle` on PATH is 4.4.1 and cannot run the plugin — use the wrapper
  (`./gradlew`), which has the cached Gradle 8 distribution.
- **Dongle host tests need `IDF_PATH`** for cJSON (`make test IDF_PATH=~/tools/esp/esp-idf`);
  a link error about `cJSON_*` is the path, not the code. The suite expects `N tests, 0 failures`.
- **The rig's reported firmware version can be stale.** After an OTA upload check the
  `uptime_s` in `GET /api/status` dropped, not just the version string. Rollback is enabled: a
  boot that never reaches WiFi + web server reverts to the previous image, so "my change is not
  there" can mean "my change bricked the boot". Read the serial log or `/api/errors`.
- **A single failed HTTPS request on the dongle produces about five stacked ERROR lines**
  (api, HTTP_CLIENT, transport_base, two esp-tls). A deliberate connectivity test therefore
  looks alarming in the log panel; say so up front and count requests, not lines.
- **SIP injection over UDP cannot deliver a datagram above the MTU** (`CONFIG_LWIP_IP4_REASSEMBLY`
  is off; ~1500 bytes fragments and is silently dropped), and the dongle has no inbound TCP
  listener. Large-request bugs (the SIP response-buffer class) are reachable only from the
  registrar side — validate them with the host tests, not on the device.
- **`fake-call.py` must send a bare number.** A display name trips `is_known_contact()` and the
  call skips the blocklist/API check; your "blocklist is broken" probe is then probing the
  contact path.
- **A C3 Super Mini plugged into the PC's USB loses WiFi.** Association fails at weak signal
  with the 8.5 dBm cap; a rig that disappears when you move it is RF, not firmware.
- **A dongle coredump decoded against the wrong ELF** yields plausible-looking nonsense frames.
  Always pull the exact-version ELF from the CDN (`dongle-crash-analysis` has the flow).
- **Phone numbers in tests must be synthetic.** The reporter's real number, email or device
  UUID never goes into a test, a commit message, a design doc or an issue comment — derive a
  synthetic one that keeps only the structural property that triggers the bug. If real PII
  landed in an unpushed commit, rewrite it before pushing.
- **`curl -d` against a servlet needs `-H 'Content-Type: application/json'`** when the handler
  reads a JSON body; without it the body arrives as form parameters and the servlet answers 400.
  That is the probe, not the server.
- **The Bash tool resets its working directory between calls.** Use absolute paths or one `cd`
  per command; never `git add -A` after a relative `cd ..`.
- **`pkill -f <pattern>` matches your own shell** when the pattern appears in the command line
  you are running, and **whatever listens on a port may be a foreign service**. To stop a local
  Jetty, resolve the PID (`ss -ltnp | grep ':8080'`), check that `ps -o args -p <pid>` shows the
  Maven run you started, and only then kill that PID.
- **The Playwright MCP writes into the repository root** (`.playwright-mcp/`), not the
  scratchpad — never `git add -A` while a browser session is open in another agent, and delete
  its screenshots before `git add`.
- **A merge is not gated by the commits it merges.** Run the gate (below) on the merged tree before
  pushing, even when every branch was green on its own. Generated code, `CMakeLists.txt` and
  `scheduler.c`/`web.c` are exactly where dongle merges break (CLAUDE.md records the history).

When a probe legitimately fails: send it back to the agent, or fix it if the code is yours. When it exposes something deeper than the
package (a protocol gap, a format hazard, a fleet-compatibility break), fix small ones yourself
with a regression test; spawn a package for large ones. Classics to stay paranoid about: silent
refusals (nothing may decline without a visible message — on the dongle, WARN/ERROR is the
visible message, it lands in the web UI's log ring automatically), anything that changes what an
already-shipped dongle or mobile app will read, and anything that writes a user's number
into a shared place (blocklist, phonebook, spam report) without their action.

## The verification gate (before every commit)

Run every toolchain the change touches — and the Maven gate whenever `phoneblock-shared` moved,
because all Java consumers couple through it:

```bash
# Java (server, answerbot, shared, tools)
mvn -B clean install >/tmp/pb-build.log 2>&1
tail -3 /tmp/pb-build.log
grep -E '\[ERROR\]' /tmp/pb-build.log | head -20

# the Flutter app that changed
cd phoneblock_mobile && flutter analyze && flutter test            # or phoneblock_answerbot_ui

# dongle firmware
cd phoneblock-dongle/firmware/test && make test
cd phoneblock-dongle/firmware && idf.py build \
  && idf.py -B build-esp32c3 -DIDF_TARGET=esp32c3 -DSDKCONFIG=build-esp32c3/sdkconfig build \
  && idf.py -B build-esp32s3 -DIDF_TARGET=esp32s3 -DSDKCONFIG=build-esp32s3/sdkconfig build
```

All green or no commit: `BUILD SUCCESS`, analyzer with zero errors and no *new* warnings in
hand-written files, every test passing (except the known answerbot-UI starter test — say so),
both dongle targets linked, `N tests, 0 failures`. Then the **translation sync check**: a changed
German source (`de/` template, `Messages_de.properties`, `app_de.arb`, `firmware/i18n/l10n/*_de.arb`)
has its generated siblings regenerated and in the same commit. Never trust a green result from a
tree with uncommitted foreign edits; check `git status` first. A change to the API also passes
`python3 -c "import json; json.load(open('phoneblock/src/main/webapp/api/phoneblock.json'))"`.

## The run loops

Each component has its own loop; run the one that changed, in this order:

```bash
# server — http://localhost:8080/phoneblock (bin/setup-local.sh creates the local config)
cd phoneblock && mvn jetty:run
# answerbot UI inside the server: build first, Maven embeds build/web at /ab
phoneblock/bin/build-answerbot-ui.sh
# mobile — emulator or device with debugging enabled
cd phoneblock_mobile && flutter run
# dongle — host tests, then the real device
cd phoneblock-dongle/firmware/test && make test
```

**The dongle rig** `http://answerbot` is a live ESP32 on the LAN with auth disabled. Before any
reflash **capture the evidence first** — `/api/errors` is a RAM ring and the reboot erases it:

```bash
curl -s http://answerbot/api/errors  > $TMPDIR/ring-$(date +%s).json
curl -s http://answerbot/api/status  > $TMPDIR/status.json
curl -s -X POST --data-binary @phoneblock-dongle/firmware/build/phoneblock_dongle.bin \
     -H 'Content-Type: application/octet-stream' http://answerbot/api/firmware   # unsigned OTA, reboots
phoneblock-dongle/firmware/scripts/fake-call.py 0301234567 answerbot          # synthetic caller, bare number
phoneblock-dongle/firmware/scripts/fake-call.py --audio <spam-nr> answerbot   # spam call that plays the announcement (RTP)
```

Then read `/api/calls` or the web UI's "Letzte Anrufe" panel. QEMU recipes for paths that need no
hardware are in `firmware/README.md`; a software reset crashes the emulator, so reboot scenarios
are device-only. The rig is shared with the user: never flash while they are reading its panel,
print the *whole* captured ring, and restore any config you changed (e.g. `sip_transport`).

**pb-test** (`https://phoneblock.net/pb-test/`) is the deployed test instance reading live
data; `phoneblock/bin/deploy-test.sh` builds the working tree and hands the WAR to `pb-deploy`
on the server; production keeps running, only the pb-test context is stopped and redeployed. Tell the user the commit hash, the PR
link and what to try. Never leave a broken build running — the served instance is the shared
reference for bug reports.
