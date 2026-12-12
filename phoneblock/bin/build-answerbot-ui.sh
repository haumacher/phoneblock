#!/bin/bash
#
# Build the answerbot UI (phoneblock_answerbot_ui/build/web) that the WAR embeds.
#
# Uses the Flutter version pinned by the server release workflow and refuses to rewrite
# pubspec.lock: a different Flutter SDK resolves other SDK-pinned packages (e.g. test_api),
# and the then dirty working tree breaks release:prepare.

set -e

cd "$(dirname "$0")/../.."

PINNED=$(sed -n "s/.*flutter-version: *'\([^']*\)'.*/\1/p" .github/workflows/server-release.yml)
ACTUAL=$(flutter --version --machine 2>/dev/null | sed -n 's/.*"frameworkVersion": *"\([^"]*\)".*/\1/p')
if [ "$PINNED" != "$ACTUAL" ]; then
    echo "Flutter $ACTUAL found, but the release build uses Flutter $PINNED" >&2
    echo "(.github/workflows/server-release.yml). Switch the SDK, e.g.:" >&2
    echo "    (cd \"\$(dirname \"\$(command -v flutter)\")/..\" && git fetch --tags && git checkout $PINNED && flutter --version)" >&2
    exit 1
fi

cd phoneblock_answerbot_ui
flutter pub get --enforce-lockfile
flutter build web --base-href /ab/
