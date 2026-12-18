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
# Signs a release Android App Bundle (.aab) with the Play Store's upload key,
# then verifies it:
#
#   code/scripts/sign_android_aab.sh <bundle.aab>
#
# The key comes from the environment, never from the command line:
#   BEEBEEP_PLAY_UPLOAD_KEYSTORE                the upload keystore (PKCS12)
#   BEEBEEP_PLAY_UPLOAD_KEYSTORE_PASSWORD_FILE  a file holding its password
#   BEEBEEP_PLAY_UPLOAD_ALIAS                   the key's alias, "upload" if unset
#
# The password is handed to jarsigner as a file (-storepass:file), never on
# its command line, where another process could read it. The bundle is
# signed into a copy beside it, verified, and only then put in its place: a
# wrong password or a broken key leaves the bundle as it was.
#
# Needs jarsigner (a JDK) on PATH or under $JAVA_HOME/bin.
#
# ######################################################################

set -euo pipefail

die() { echo "[sign_android_aab] ERROR: $*" >&2; exit 1; }

[ $# -eq 1 ] || die "usage: $0 <bundle.aab>"
BUNDLE="$1"
[ -f "$BUNDLE" ] || die "no bundle at $BUNDLE"

KEYSTORE="${BEEBEEP_PLAY_UPLOAD_KEYSTORE:-}"
PASSWORD_FILE="${BEEBEEP_PLAY_UPLOAD_KEYSTORE_PASSWORD_FILE:-}"
ALIAS="${BEEBEEP_PLAY_UPLOAD_ALIAS:-upload}"
[ -n "$KEYSTORE" ] || die "BEEBEEP_PLAY_UPLOAD_KEYSTORE names no keystore"
[ -f "$KEYSTORE" ] || die "no keystore at $KEYSTORE"
[ -n "$PASSWORD_FILE" ] || die "BEEBEEP_PLAY_UPLOAD_KEYSTORE_PASSWORD_FILE names no password file"
[ -f "$PASSWORD_FILE" ] || die "no password file at $PASSWORD_FILE"

JARSIGNER="$(command -v jarsigner || true)"
if [ -z "$JARSIGNER" ] && [ -n "${JAVA_HOME:-}" ] && [ -x "$JAVA_HOME/bin/jarsigner" ]; then
  JARSIGNER="$JAVA_HOME/bin/jarsigner"
fi
[ -n "$JARSIGNER" ] || die "jarsigner not found: install a JDK, or set JAVA_HOME"

SIGNED="$BUNDLE.signing"
rm -f -- "$SIGNED"
trap 'rm -f -- "$SIGNED"' EXIT

"$JARSIGNER" -keystore "$KEYSTORE" -storetype PKCS12 -storepass:file "$PASSWORD_FILE" \
  -sigalg SHA256withRSA -digestalg SHA-256 -signedjar "$SIGNED" "$BUNDLE" "$ALIAS" > /dev/null \
  || die "jarsigner could not sign $BUNDLE (wrong password, alias or keystore?)"

VERIFY="$("$JARSIGNER" -verify "$SIGNED" 2>&1 || true)"
case "$VERIFY" in
  *"jar verified."*) ;;
  *) die "the signed bundle does not verify" ;;
esac

mv -f -- "$SIGNED" "$BUNDLE"
trap - EXIT
echo "[sign_android_aab] signed and verified: $BUNDLE (alias $ALIAS)"
