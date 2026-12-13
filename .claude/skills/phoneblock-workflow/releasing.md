# Releasing

Releases are the user's action — each needs credentials you do not hold (the KeePassXC OTA
signing key, the `phoneblock.net` SSH deploy, the Play Store keystore). Your job is to make a
release *ready* and say so:

- **Server**: notes file complete, `gh issue list` holds nothing blocking, master gate green.
  The user runs `phoneblock/bin/release.sh` (`release:prepare` tags `<version>`; the
  `server-release.yml` workflow attaches the WAR to the GitHub release) and then
  `ssh phoneblock.net sudo pb-deploy <version> pb-test`, later `... phoneblock`. `pb-deploy`
  stops only that context via the Tomcat manager, backs up the H2 files and the current WAR,
  exchanges the WAR, waits for autoDeploy to bring the new version up and then follows the
  context's log; `--rollback <context> [--with-db]` undoes it. `deploy-test.sh` pushes a snapshot of
  the working tree to pb-test the same way.
- **Dongle**: follow `phoneblock-dongle/RELEASE.md`. Branch `dongle-X.Y.x` at the rc tag
  *immediately* (CLAUDE.md); notes at `firmware/release-notes/X.Y.Z.md` must exist before
  `dongle-vX.Y.Z-rc1` is cut; `release.sh` builds, signs, uploads and flips the channel
  manifest, pushing the tag only after the upload succeeded. UI/mail strings are bundled per
  firmware version (`scripts/i18n-assets.sh`, run by `release.sh`); audio (announcements,
  dialog clips) is a separate channel `audio/v<N>/` published on its own with
  `scripts/audio-assets.sh`, no firmware release needed — `N` changes only with an incompatible
  audio file format, and a firmware reading `v<N>` must find it published before it ships.
  Dialog sentences: `i18n/l10n/dialog/dialog_de.arb` → `translateArb` →
  `scripts/tts-dialog.py` (ElevenLabs; key in `~/.gradle/gradle.properties`, speakers in
  `i18n/audio/dialog/speakers.json`; the audio is not in git: `--fetch`/`--upload` the masters
  from/to the CDN `audio/tts/`).
- **Mobile**: bump `version:` in `pubspec.yaml`, add the fastlane changelog for the new
  versionCode, tag `pb-mobile-<version>`; the GitHub Action builds and publishes the release.
