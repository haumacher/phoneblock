#!/bin/sh
# Creates the root file system of the build image for the armhf package: a
# Raspbian with the build dependencies from debian/control.
#
# Debian and Raspberry Pi OS both call their architecture armhf, but Debian's
# needs ARMv7, also in the start-up code and libgcc that the linker adds. Only
# Raspbian's toolchain builds a package that runs on the ARMv6 of a Raspberry
# Pi 1 or Zero as well; on ARMv7 and Debian it runs just the same.
#
# The dongle-linux workflow makes the image of it (input raspbian_images) and
# builds each release in it: under emulation, creating this root takes longer
# than building the package.
#
# Usage, as root on a throwaway machine with mmdebstrap, arch-test and an
# emulation of ARM (binfmt), as the workflow has them:
#   debian/raspbian-root.sh SUITE ROOTFS.tar
set -eu

SUITE=$1
OUT=$2
MIRROR=http://raspbian.raspberrypi.com/raspbian
# Not a newer or older one without a look: this package is the trust anchor.
# Its key A0DA38D0D76E8B5D638872819165938D90FDDD2E has a SHA-256
# self-signature, without which APT in Trixie rejects it.
KEYRING_DEB=pool/main/r/raspbian-archive-keyring/raspbian-archive-keyring_20120528.4_all.deb
KEYRING_SHA256=eb2bc175ecfad128ece8222b42eefabd0a2846afd14f3af04364f4a047cbc88f
KEYRING=/usr/share/keyrings/raspbian-archive-keyring.gpg

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
curl -fsSL -o "$tmp/keyring.deb" "$MIRROR/$KEYRING_DEB"
echo "$KEYRING_SHA256  $tmp/keyring.deb" | sha256sum -c -
dpkg-deb -x "$tmp/keyring.deb" "$tmp/keyring"
# At the path it has in the image, because signed-by is valid in both.
install -D -m 644 "$tmp/keyring$KEYRING" "$KEYRING"

# The names in Build-Depends, without their versions, comma separated.
depends=$(sed -n '/^Build-Depends:/,/^[^ B]/{s/^Build-Depends://;/^[^ ]/d;p}' "$(dirname "$0")/control" \
    | sed 's/([^)]*)//g' | tr -d ' \n')

mmdebstrap --mode=root --architectures=armhf --variant=buildd \
    --include="apt,ca-certificates,dpkg-dev,git,raspbian-archive-keyring,$depends" \
    "$SUITE" "$OUT" "deb [signed-by=$KEYRING] $MIRROR $SUITE main"
