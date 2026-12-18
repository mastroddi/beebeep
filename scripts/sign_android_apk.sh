#!/bin/bash
# ######################################################################
#
# BeeBEEP
#
# Peer-to-peer (P2P) secure messenger for mobile and desktop platforms.
#
# Copyright (C) 2010-2026 Marco Mastroddi
# SPDX-License-Identifier: GPL-3.0-only
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License version 3 as
# published by the Free Software Foundation.
#
# This program is distributed in the hope that it will be useful, but
# WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
# General Public License for more details. You should have received a
# copy of it along with this program (LICENSE); if not, see
# <https://www.gnu.org/licenses/>.
#
# Author: Marco Mastroddi <https://www.marcomastroddi.com>
#
# ######################################################################
#
# Signs a release Android package (.apk), the one given out as a file, with
# the app signing key, then verifies it:
#
#   code/scripts/sign_android_apk.sh <package.apk>
#
# The key comes from the environment, never from the command line, the same
# one and by the same variables as the bundle's (sign_android_aab.sh):
#   BEEBEEP_PLAY_UPLOAD_KEYSTORE                the keystore (PKCS12)
#   BEEBEEP_PLAY_UPLOAD_KEYSTORE_PASSWORD_FILE  a file holding its password
#   BEEBEEP_PLAY_UPLOAD_ALIAS                   the key's alias, "upload" if unset
#
# **Android updates an installed app only with a package of the same key**: a
# package given out with another one can never be followed by an update. So
# the certificate's SHA-256 is printed, to compare with the last release's.
#
# The password is handed to apksigner as a file (--ks-pass file:), never on
# its command line, where another process could read it. The package is
# signed into a copy beside it, verified, and only then put in its place: a
# wrong password or a broken key leaves the package as it was. A signature
# it already has (a development key's, the build's) is replaced. **Nothing
# may touch the package afterwards**: zipalign belongs before, and Gradle
# has already done it.
#
# Needs apksigner: on PATH, or the newest build-tools of the SDK that
# $ANDROID_SDK_ROOT or $ANDROID_HOME names; and a Java for it.
#
# ######################################################################

set -euo pipefail

die() { echo "[sign_android_apk] ERROR: $*" >&2; exit 1; }

[ $# -eq 1 ] || die "usage: $0 <package.apk>"
PACKAGE="$1"
[ -f "$PACKAGE" ] || die "no package at $PACKAGE"

KEYSTORE="${BEEBEEP_PLAY_UPLOAD_KEYSTORE:-}"
PASSWORD_FILE="${BEEBEEP_PLAY_UPLOAD_KEYSTORE_PASSWORD_FILE:-}"
ALIAS="${BEEBEEP_PLAY_UPLOAD_ALIAS:-upload}"
[ -n "$KEYSTORE" ] || die "BEEBEEP_PLAY_UPLOAD_KEYSTORE names no keystore"
[ -f "$KEYSTORE" ] || die "no keystore at $KEYSTORE"
[ -n "$PASSWORD_FILE" ] || die "BEEBEEP_PLAY_UPLOAD_KEYSTORE_PASSWORD_FILE names no password file"
[ -f "$PASSWORD_FILE" ] || die "no password file at $PASSWORD_FILE"

APKSIGNER="$(command -v apksigner || true)"
SDK="${ANDROID_SDK_ROOT:-${ANDROID_HOME:-}}"
if [ -z "$APKSIGNER" ] && [ -n "$SDK" ]; then
  # The newest by number: 9.0.0 comes before 36.0.0. No sort -V, which an older macOS lacks.
  NEWEST="$(ls "$SDK/build-tools" 2> /dev/null | grep -E '^[0-9]+\.[0-9]+\.[0-9]+$' | sort -t. -k1,1n -k2,2n -k3,3n | tail -1 || true)"
  if [ -n "$NEWEST" ] && [ -x "$SDK/build-tools/$NEWEST/apksigner" ]; then
    APKSIGNER="$SDK/build-tools/$NEWEST/apksigner"
  fi
fi
[ -n "$APKSIGNER" ] || die "apksigner not found: put it on PATH, or set ANDROID_SDK_ROOT to the SDK that has it"

SIGNED="$PACKAGE.signing"
rm -f -- "$SIGNED"
trap 'rm -f -- "$SIGNED"' EXIT

# No v4 signature: it is a second file beside the package, of use to adb alone.
"$APKSIGNER" sign --ks "$KEYSTORE" --ks-type PKCS12 --ks-pass "file:$PASSWORD_FILE" --ks-key-alias "$ALIAS" \
  --v4-signing-enabled false --out "$SIGNED" "$PACKAGE" > /dev/null \
  || die "apksigner could not sign $PACKAGE (wrong password, alias or keystore?)"

VERIFY="$("$APKSIGNER" verify --print-certs "$SIGNED")" || die "the signed package does not verify"
CERTIFICATE="$(printf '%s\n' "$VERIFY" | sed -n 's/^.*certificate SHA-256 digest: //p' | sort -u)"
[ -n "$CERTIFICATE" ] || die "the signed package names no certificate"

mv -f -- "$SIGNED" "$PACKAGE"
trap - EXIT
echo "[sign_android_apk] signed and verified: $PACKAGE (alias $ALIAS)"
echo "[sign_android_apk] certificate SHA-256: $CERTIFICATE"
