#!/bin/sh
# Builds the binary package inside a clean Debian container, as the
# dongle-linux workflow does (.github/workflows/dongle-linux.yml):
#
#   docker run --rm -v "$PWD":/src -w /src/phoneblock-dongle debian:bookworm \
#       debian/ci-build.sh [--test]
#
# Runs as root in the container: installs the build dependencies from
# debian/control, optionally runs the Linux host tests (--test), and builds
# with debian/build-deb.sh. The packages end up in phoneblock-dongle/dist/.
#
# armhf is built in the Raspbian image instead of debian:<suite>
# (debian/raspbian-root.sh says why), which has the dependencies installed.
set -eu

cd "$(dirname "$0")/.."

export DEBIAN_FRONTEND=noninteractive
# An image that has everything skips APT, which takes minutes under emulation.
# After a new entry in Build-Depends, an older image installs what it lacks.
if command -v git >/dev/null && dpkg-checkbuilddeps; then
    install=
else
    install=yes
    apt-get update -qq
    apt-get install -y -qq --no-install-recommends git ca-certificates dpkg-dev >/dev/null
fi

# The checkout belongs to the host user, not to root in the container.
git config --global --add safe.directory '*'

debian/build-deb.sh --changelog-only
if [ -n "$install" ]; then apt-get build-dep -y -qq ./ >/dev/null; fi

if [ "${1:-}" = --test ]; then
    make -C firmware/test test-linux
fi

debian/build-deb.sh -b

# APT installs an armhf package on a Raspberry Pi 1 or Zero without a warning,
# so it must not need more than their ARMv6 (discussion #910).
if [ "$(dpkg --print-architecture)" = armhf ]; then
    cpu=$(readelf -A firmware/build/linux-host/phoneblock-dongle | sed -n 's/^ *Tag_CPU_arch: //p')
    echo "armhf binary built for ARM$cpu"
    case $cpu in
    v6*) ;;
    *)  echo "ERROR: the armhf package must run on ARMv6, build it in Raspbian (debian/raspbian-root.sh)." >&2
        exit 1 ;;
    esac
fi
