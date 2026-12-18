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
# Builds the macOS packages from one Release build, outside the Mac App
# Store (Developer ID):
#
#   beebeep-<version>-macos-<arch>.dmg   BeeBEEP.app and a link to
#                                        /Applications over a background
#                                        picture, signed, notarized and
#                                        stapled
#   beebeep-relay-<version>-macos-<arch>.zip
#                                        the relay's folder: the executable,
#                                        its Qt in Frameworks/ and PlugIns/,
#                                        a launchd example; signed and
#                                        notarized (a zip takes no staple)
#
# **The relay is a product of its own**, never inside the client's image.
#
# The bundle: Qt's frameworks and plugins by macdeployqt, the plugins then
# made exactly what the plugin policy allows (cmake/BeebeepPluginPolicy.cmake,
# macos-client and macos-relay); BeeBEEP's own plugins split as a bundle
# wants them -- the library under Contents/PlugIns/<name>/, its manifest,
# signature, translations and licenses under Contents/Resources/plugins/<name>/,
# where BeeBEEP looks for them in a bundle.
#
# **The call and screen share plugins are in the image**, each split so.
# **Two signatures on a plugin, in this order**: Apple's (codesign) first,
# since it writes into the library; then BeeBEEP's own (Ed25519 over the
# library's bytes, sdk/sign_plugin.sh, the key $BEEBEEP_PLUGIN_SIGNING_KEY
# names, default ~/.config/beebeep/plugin-signing-key.pem) over the bytes
# the bundle carries. No key, no image: a BeeBEEP whose calls or screen
# sharing silently do not load is what this refuses to make. The bundle is
# sealed last, so the .sig files are inside its seal.
#
# Usage:
#   scripts/deploy_macos.sh --qt ~/Qt/6.12.1/macos [--build-dir DIR] [--out DIR]
#                           [--arch arm64|x86_64|universal]
#                           [--skip-build] [--only dmg|relay] [--openssl-dir DIR]
#                           [--identity ID] [--notary-key-id ID --notary-issuer ID [--notary-key FILE]]
#                           [--notary-profile NAME] [--no-notarize] [--unsigned-plugins]
#                           [--dmgbuild FILE] [--allow-dirty]
#
# --arch: what the packages run on -- universal by default, both slices in
# every binary, one image for every Mac (what WhatsApp
# and Telegram ship, and an Intel image runs on Apple silicon only through
# Rosetta, its first start above 30 s); arm64 or x86_64 for one
# architecture alone. The audio libraries must be built for it first
# (build_audio_libs.sh --macos-arch, the same word); Qt and the static
# OpenSSL are universal already. Another architecture than the Mac's
# builds in build/deploy-macos-release-<arch>, and the package names say
# it.
# --identity: the "Developer ID Application" certificate, by SHA-1 or name
# (default $BEEBEEP_MACOS_DEVELOPER_ID, else the keychain's). A name, or
# none, picks the valid certificate that expires last.
# --notary-key-id, --notary-issuer, --notary-key: an App Store Connect API
# key, the way preferred to authenticate with the notary service -- a file,
# not a keychain entry. The key's ID and the issuer's ID come from the
# options, else $BEEBEEP_NOTARY_KEY_ID and $BEEBEEP_NOTARY_ISSUER, else the
# KEY_ID= and ISSUER_ID= lines of ~/.config/beebeep/notary-api.conf; the
# .p8 file from --notary-key, else $BEEBEEP_NOTARY_KEY, else
# ~/.config/beebeep/AuthKey_<key id>.p8 (owner-only, 0600).
# --notary-profile: with no API key, the notarytool keychain profile
# (default BEEBEEP_DEV_PASSWORD; `xcrun notarytool store-credentials` makes one).
# --no-notarize: a local trial, signed but not sent to Apple; Gatekeeper
# refuses it on any other Mac.
# --unsigned-plugins: a build proof only, NEVER for distribution -- the
# plugins are left without BeeBEEP's signature, and every normal
# installation refuses them (no calls, no screen sharing). The packages go
# into <out>/unsigned-plugins-NOT-FOR-DISTRIBUTION/.
# --dmgbuild: the dmgbuild that writes the image's window (default
# $BEEBEEP_DMGBUILD, else the one on PATH), installed as
# scripts/dmg_requirements.txt says, in the version pinned there. It writes
# Finder's layout file itself, so no Finder, no logged-in screen and no
# permission to drive another application is needed. Without it no image is
# made: never a plain one in its place.
# --allow-dirty: a local trial from uncommitted changes, NEVER for
# distribution. Without it a tree with uncommitted changes is refused: the
# binary would hold code its commit does not (its start line and --version
# say "+dirty").
#
# Defaults: build/deploy-macos-release (the Release configure, its own
# directory), build/deploy-macos-packages (the packages), the static OpenSSL
# of scripts/build_openssl_apple.sh in ~/Sources/openssl-apple/openssl-3.5.8
# ($BEEBEEP_OPENSSL_APPLE_DIR). The audio libraries are the ones
# scripts/build_audio_libs.sh built. Needs cmake, ninja, Xcode's command
# line tools, openssl 3 (Homebrew's: macOS's own is LibreSSL) and, for the
# image, dmgbuild.
#
# The packages are universal unless --arch says one architecture, and run on
# macOS 14.4 or newer (CMAKE_OSX_DEPLOYMENT_TARGET, the audio libraries
# built for the same).

set -euo pipefail
umask 022

SCRIPT_DIR="$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )"
REPO_DIR="$( dirname "$SCRIPT_DIR" )"
VERSION="$( tr -d '[:space:]' < "$REPO_DIR/Version.txt" )"
HOST_ARCH="$( uname -m )"
ARCH="universal"

QT_DIR="${BEEBEEP_QT_DIR:-}"
BUILD_DIR="$REPO_DIR/build/deploy-macos-release"
OUT_DIR="$REPO_DIR/build/deploy-macos-packages"
SKIP_BUILD=0
ONLY=""
OPENSSL_DIR="${BEEBEEP_OPENSSL_APPLE_DIR:-$HOME/Sources/openssl-apple/openssl-3.5.8}"
IDENTITY="${BEEBEEP_MACOS_DEVELOPER_ID:-}"
NOTARY_PROFILE="BEEBEEP_DEV_PASSWORD"
NOTARY_KEY_ID="${BEEBEEP_NOTARY_KEY_ID:-}"
NOTARY_ISSUER="${BEEBEEP_NOTARY_ISSUER:-}"
NOTARY_KEY="${BEEBEEP_NOTARY_KEY:-}"
NOTARY_CONF="$HOME/.config/beebeep/notary-api.conf"
NOTARIZE=1
UNSIGNED_PLUGINS=0
ALLOW_DIRTY=0
DMGBUILD="${BEEBEEP_DMGBUILD:-}"
DMG_ASSETS="$REPO_DIR/assets/macos/dmg"
SIGNING_KEY="${BEEBEEP_PLUGIN_SIGNING_KEY:-$HOME/.config/beebeep/plugin-signing-key.pem}"
SIGN_PLUGIN="$REPO_DIR/sdk/sign_plugin.sh"
ENTITLEMENTS="$REPO_DIR/assets/macos/beebeep.entitlements"

while [ $# -gt 0 ]; do
  case "$1" in
    --qt) QT_DIR="$2"; shift 2 ;;
    --build-dir) BUILD_DIR="$2"; shift 2 ;;
    --out) OUT_DIR="$2"; shift 2 ;;
    --arch) ARCH="$2"; shift 2 ;;
    --skip-build) SKIP_BUILD=1; shift ;;
    --only) ONLY="$2"; shift 2 ;;
    --openssl-dir) OPENSSL_DIR="$2"; shift 2 ;;
    --identity) IDENTITY="$2"; shift 2 ;;
    --notary-profile) NOTARY_PROFILE="$2"; shift 2 ;;
    --notary-key-id) NOTARY_KEY_ID="$2"; shift 2 ;;
    --notary-issuer) NOTARY_ISSUER="$2"; shift 2 ;;
    --notary-key) NOTARY_KEY="$2"; shift 2 ;;
    --no-notarize) NOTARIZE=0; shift ;;
    --unsigned-plugins) UNSIGNED_PLUGINS=1; shift ;;
    --dmgbuild) DMGBUILD="$2"; shift 2 ;;
    --allow-dirty) ALLOW_DIRTY=1; shift ;;
    -h|--help) sed -n '26,113p' "$0"; exit 0 ;;
    *) echo "Unknown option: $1" >&2; exit 2 ;;
  esac
done

# Every path option made absolute against the folder the script was started
# from: the steps below change folder (a plugin's files are copied from
# inside its build folder), and a relative path would then name another
# place -- the bundle silently missing what was copied there.
absolute_path() {
  case "$1" in
    ''|/*) printf '%s' "$1" ;;
    *) printf '%s/%s' "$PWD" "$1" ;;
  esac
}
QT_DIR="$( absolute_path "$QT_DIR" )"
BUILD_DIR="$( absolute_path "$BUILD_DIR" )"
OUT_DIR="$( absolute_path "$OUT_DIR" )"
OPENSSL_DIR="$( absolute_path "$OPENSSL_DIR" )"
NOTARY_KEY="$( absolute_path "${NOTARY_KEY:-}" )"
DMGBUILD="$( absolute_path "$DMGBUILD" )"

log() { echo "[deploy_macos] $*"; }
die() { echo "[deploy_macos] ERROR: $*" >&2; exit 1; }
wanted() { [ -z "$ONLY" ] || [ "$ONLY" = "$1" ]; }

[ "$(uname -s)" = "Darwin" ] || die "macOS only"
case "$ONLY" in ''|dmg|relay) ;; *) die "--only takes dmg or relay" ;; esac
case "$ARCH" in
  arm64|x86_64) OSX_ARCHITECTURES="$ARCH" ;;
  universal) OSX_ARCHITECTURES="arm64;x86_64" ;;
  *) die "--arch takes arm64, x86_64 or universal" ;;
esac
# Another architecture than the Mac's: a build folder of its own, never
# mixed with the default one.
if [ "$ARCH" != "$HOST_ARCH" ] && [ "$BUILD_DIR" = "$REPO_DIR/build/deploy-macos-release" ]; then
  BUILD_DIR="$REPO_DIR/build/deploy-macos-release-$ARCH"
fi
[ -n "$QT_DIR" ] && [ -x "$QT_DIR/bin/macdeployqt" ] || die "--qt must point at a Qt 6.12 macos folder"
# sign_plugin.sh needs openssl 3 (pkeyutl -rawin); macOS's own is LibreSSL.
if [ -x /opt/homebrew/opt/openssl@3/bin/openssl ]; then
  PATH="/opt/homebrew/opt/openssl@3/bin:$PATH"
elif [ -x /usr/local/opt/openssl@3/bin/openssl ]; then
  PATH="/usr/local/opt/openssl@3/bin:$PATH"
fi
openssl version | grep -q '^OpenSSL 3' || die "openssl 3 is needed on PATH (brew install openssl@3)"

# The dirty check's pathspec, shared with GenerateVersionInfo.cmake (a generated .qm is left out: the file says why).
DIRTY_PATHSPEC=()
while IFS= read -r spec_line || [ -n "$spec_line" ]; do
  spec_line="${spec_line%$'\r'}"
  case "$spec_line" in ''|'#'*) ;; *) DIRTY_PATHSPEC+=( "$spec_line" ) ;; esac
done < "$REPO_DIR/cmake/DirtyCheckPathspec.txt"
# **Deliberately before anything is built**: a package names its commit, and from a tree with uncommitted changes the
# binary holds code that commit does not. Only --allow-dirty, for a trial never distributed, goes on.
if command -v git > /dev/null && git -C "$REPO_DIR" ls-files --error-unmatch -- CMakeLists.txt > /dev/null 2>&1 \
   && [ -n "$( git -C "$REPO_DIR" status --porcelain -- "${DIRTY_PATHSPEC[@]}" )" ]; then
  [ "$ALLOW_DIRTY" -eq 1 ] || die "uncommitted changes in $REPO_DIR: the package would name a commit it is not (commit first, or --allow-dirty for a trial never distributed)"
  log "WARNING: uncommitted changes -- a local trial, never for distribution (the binary says +dirty)"
fi

# Before anything is built: the tool and the picture of the image's window.
if wanted dmg; then
  [ -n "$DMGBUILD" ] || DMGBUILD="$( command -v dmgbuild || true )"
  DMGBUILD_PINNED="$( sed -n 's/^dmgbuild==\([^ ]*\).*/\1/p' "$SCRIPT_DIR/dmg_requirements.txt" )"
  [ -n "$DMGBUILD" ] && [ -x "$DMGBUILD" ] \
    || die "dmgbuild is needed for the image's window (--dmgbuild FILE or PATH): python3 -m venv <folder> && <folder>/bin/pip install --require-hashes -r $SCRIPT_DIR/dmg_requirements.txt"
  [ "$( "$DMGBUILD" --version 2> /dev/null )" = "dmgbuild $DMGBUILD_PINNED" ] \
    || die "$DMGBUILD is not dmgbuild $DMGBUILD_PINNED, the version scripts/dmg_requirements.txt pins"
  [ -f "$DMG_ASSETS/background.tiff" ] \
    && [ "$( shasum -a 256 "$DMG_ASSETS/background.svg" | cut -d' ' -f1 )" = "$( cat "$DMG_ASSETS/background.svg.sha256" 2> /dev/null )" ] \
    || die "the image's background picture is not the one of its drawing (run scripts/generate_dmg_background.sh, look at it and commit it)"
fi

# Before anything is built: without the key the image could not carry its plugins.
if [ "$UNSIGNED_PLUGINS" -eq 1 ]; then
  OUT_DIR="$OUT_DIR/unsigned-plugins-NOT-FOR-DISTRIBUTION"
  log "--unsigned-plugins: a build proof, NEVER for distribution -- every normal installation refuses the unsigned plugins"
elif wanted dmg; then
  [ -f "$SIGNING_KEY" ] || die "the plugins cannot be signed: no key at $SIGNING_KEY (BEEBEEP_PLUGIN_SIGNING_KEY names another)"
fi

# The Developer ID certificate, by its SHA-1: a name matches every copy of
# a certificate the keychains hold twice, and codesign refuses an ambiguous one.
# Of the valid ones whose name starts with $1, the one that expires last:
# a Developer ID from the G2 authority is renewed every year, and the old
# and the new certificate are both valid until the old one expires.
newest_identity() {
  local hash end end_epoch best="" best_epoch=0
  for hash in $( security find-identity -v -p codesigning | grep -F "\"$1" | awk '{ print $2 }' | sort -u ); do
    end="$( security find-certificate -a -Z -p -c "$1" \
      | awk -v h="$hash" '/^SHA-1 hash:/ { on = ( $3 == h ); next } on && /BEGIN CERT/ { pem = 1 } on && pem { print } /END CERT/ { pem = 0 }' \
      | openssl x509 -noout -enddate 2> /dev/null | sed 's/^notAfter=//' || true )"
    end_epoch="$( LC_ALL=C date -j -u -f "%b %e %T %Y %Z" "$end" +%s 2> /dev/null || echo 0 )"
    if [ -z "$best" ] || [ "$end_epoch" -gt "$best_epoch" ]; then
      best="$hash"
      best_epoch="$end_epoch"
    fi
  done
  echo "$best"
}
if [ -z "$IDENTITY" ]; then
  IDENTITY="$( newest_identity "Developer ID Application:" )"
  [ -n "$IDENTITY" ] || die "no \"Developer ID Application\" certificate in the keychain (--identity names one)"
elif ! [[ "$IDENTITY" =~ ^[0-9A-Fa-f]{40}$ ]]; then
  IDENTITY="$( newest_identity "$IDENTITY" )"
  [ -n "$IDENTITY" ] || die "no valid code signing certificate named as --identity says"
fi
log "signing with $( security find-identity -v -p codesigning | grep "$IDENTITY" | head -1 | sed 's/^ *[0-9]*) [0-9A-F]* //' )"
CODESIGN=( codesign --force --timestamp --options runtime --sign "$IDENTITY" )

# How notarytool authenticates: an API key when its IDs are known (the conf
# file is read line by line, never sourced), the keychain profile otherwise.
conf_value() { [ -f "$NOTARY_CONF" ] && sed -n "s/^$1=//p" "$NOTARY_CONF" | head -1 | tr -d '[:space:]"' || true; }
[ -n "$NOTARY_KEY_ID" ] || NOTARY_KEY_ID="$( conf_value KEY_ID )"
[ -n "$NOTARY_ISSUER" ] || NOTARY_ISSUER="$( conf_value ISSUER_ID )"
if [ -n "$NOTARY_KEY_ID" ] || [ -n "$NOTARY_ISSUER" ]; then
  [ -n "$NOTARY_KEY_ID" ] && [ -n "$NOTARY_ISSUER" ] || die "an API key needs both its key ID and its issuer ID"
  [ -n "$NOTARY_KEY" ] || NOTARY_KEY="$HOME/.config/beebeep/AuthKey_$NOTARY_KEY_ID.p8"
  if [ "$NOTARIZE" -eq 1 ]; then
    [ -f "$NOTARY_KEY" ] || die "no API key file at $NOTARY_KEY"
    [ "$( stat -f '%Lp' "$NOTARY_KEY" )" = "600" ] || die "$NOTARY_KEY must be owner-only (chmod 600)"
  fi
  NOTARY_AUTH=( --key "$NOTARY_KEY" --key-id "$NOTARY_KEY_ID" --issuer "$NOTARY_ISSUER" )
  NOTARY_WHAT="the API key $NOTARY_KEY_ID"
else
  NOTARY_AUTH=( --keychain-profile "$NOTARY_PROFILE" )
  NOTARY_WHAT="the keychain profile $NOTARY_PROFILE"
fi

WORK_DIR="$BUILD_DIR/deploy-work"
mkdir -p "$OUT_DIR"
rm -rf "$WORK_DIR"
mkdir -p "$WORK_DIR"

# ------------------------------------------------------------------------------
# 1. The Release build
# ------------------------------------------------------------------------------
# No development signature (BEEBEEP_MACOS_SIGN_IDENTITY empty): the packages
# are signed below, once, as they ship.
if [ "$SKIP_BUILD" -eq 0 ]; then
  log "configuring $BUILD_DIR (Release)"
  cmake -S "$REPO_DIR" -B "$BUILD_DIR" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$QT_DIR" \
    -DBEEBEEP_OPENSSL_APPLE_DIR="$OPENSSL_DIR" -DBEEBEEP_REQUIRE_AUDIO_LIBS=ON -DBEEBEEP_MACOS_SIGN_IDENTITY= \
    -DCMAKE_OSX_ARCHITECTURES="$OSX_ARCHITECTURES" -DCMAKE_CXX_FLAGS=-g \
    > "$BUILD_DIR/configure.log"
  log "building beebeep, beebeep-relay and the plugins"
  cmake --build "$BUILD_DIR" --target beebeep beebeep-relay beebeep-plugin-call beebeep-plugin-screenshare > "$BUILD_DIR/build.log"
fi

# ------------------------------------------------------------------------------
# The symbols
# ------------------------------------------------------------------------------
# What reads a crash of this build, and a build already out cannot get them
# afterwards. -g changes no optimisation; dsymutil reads the object files
# this build left, so it runs here, on the binaries as they were linked.
# **Never in a package and never on a download page**: one archive beside
# them, for us. The packaging below strips, thins and signs; none of that
# changes a binary's UUID, which is how a dSYM finds it.
SYMBOLS_NAME="beebeep-$VERSION-symbols-macos-$ARCH"
SYMBOLS_ROOT="$WORK_DIR/$SYMBOLS_NAME"
log "writing $SYMBOLS_NAME"
mkdir -p "$SYMBOLS_ROOT"
for binary in "$BUILD_DIR/beebeep.app/Contents/MacOS/beebeep" "$BUILD_DIR/beebeep-relay" "$BUILD_DIR"/plugins/*/libbeebeep-plugin-*.dylib; do
  symbols_log="$( dsymutil "$binary" -o "$SYMBOLS_ROOT/$( basename "$binary" ).dSYM" 2>&1 )" || die "dsymutil failed on $binary: $symbols_log"
  case "$symbols_log" in
    *"no debug symbols"*) die "$binary has no debug symbols (configure the build directory again)" ;;
  esac
done
ditto -c -k --keepParent "$SYMBOLS_ROOT" "$OUT_DIR/$SYMBOLS_NAME.zip"

# ------------------------------------------------------------------------------
# What both packages share
# ------------------------------------------------------------------------------
# The plugins the image carries, each split as a bundle wants it: the call
# plugin with the four license texts of the audio libraries it holds, the
# screen share plugin with its manifest (their strings are in BeeBEEP's own
# translations).
PACKAGED_PLUGINS="call screenshare"

# plugin_resource_files <id>: the files Contents/Resources/plugins/<id>/ must hold
plugin_resource_files() {
  case "$1" in
    call) echo "manifest.json licenses/Opus.txt licenses/Ogg.txt licenses/WebRtcAudioProcessing.txt licenses/Abseil.txt" ;;
    screenshare) echo "manifest.json" ;;
    *) die "no file list for the plugin $1" ;;
  esac
}

# check_plugins <bundle>: every packaged plugin's library is in
# Contents/PlugIns/<id>/ and, unless --unsigned-plugins, its signature in
# Contents/Resources/plugins/<id>/ verifies against the public key compiled
# into BeeBEEP -- not the private key's own, which would pass a key BeeBEEP
# does not know
check_plugins() {
  local id library signature pair="$WORK_DIR/check-plugin"
  for id in $PACKAGED_PLUGINS; do
    library="$1/Contents/PlugIns/$id/libbeebeep-plugin-$id.dylib"
    signature="$1/Contents/Resources/plugins/$id/libbeebeep-plugin-$id.dylib.sig"
    [ -f "$library" ] || die "the $id plugin's library is missing from $1"
    if [ "$UNSIGNED_PLUGINS" -eq 1 ]; then
      [ ! -e "$signature" ] || die "an --unsigned-plugins bundle holds a signature: $signature"
      continue
    fi
    rm -rf "$pair"
    mkdir -p "$pair"
    cp "$library" "$pair/library.dylib"
    cp "$signature" "$pair/library.dylib.sig"
    "$SIGN_PLUGIN" verify-embedded "$pair/library.dylib" > /dev/null \
      || die "the $id plugin in $1 does not verify against BeeBEEP's plugin key"
    rm -rf "$pair"
  done
}

# macho_files <dir>: every Mach-O file below dir
macho_files() {
  find "$1" -type f \( -perm -u+x -o -name '*.dylib' \) -exec sh -c 'file -b "$1" | grep -q Mach-O' _ {} \; -print
}

# drop_build_rpaths <binary>: the build tree's absolute run paths go; the
# relative ones (@executable_path, @loader_path) stay. Each one once: a
# universal binary lists its run paths in every slice, and install_name_tool
# removes a path from all of them at the first call.
drop_build_rpaths() {
  local rpath
  for rpath in $( otool -l "$1" | awk '/LC_RPATH/ { getline; getline; print $2 }' | sort -u ); do
    case "$rpath" in
      @executable_path/*|@loader_path/*) ;;
      *) install_name_tool -delete_rpath "$rpath" "$1" ;;
    esac
  done
}

# thin_tree <dir>: Qt's binaries are universal; for one architecture the
# other slice is dead weight. Universal: every binary must hold both.
thin_tree() {
  if [ "$ARCH" = "universal" ]; then
    log "checking $( basename "$1" ) holds arm64 and x86_64 everywhere"
    macho_files "$1" | while read -r binary; do
      archs=" $( lipo -archs "$binary" ) "
      case "$archs" in *" arm64 "*) ;; *) die "$binary is not universal:$archs" ;; esac
      case "$archs" in *" x86_64 "*) ;; *) die "$binary is not universal:$archs" ;; esac
    done
    return
  fi
  log "thinning $( basename "$1" ) to $ARCH"
  macho_files "$1" | while read -r binary; do
    if [ "$( lipo -archs "$binary" )" != "$ARCH" ]; then
      lipo "$binary" -thin "$ARCH" -output "$binary.thin" || die "$binary has no $ARCH slice"
      mv "$binary.thin" "$binary"
    fi
  done
}

# The oldest macOS the packages run on: CMAKE_OSX_DEPLOYMENT_TARGET of the
# build, LSMinimumSystemVersion of the bundle.
MIN_MACOS="14.4"

# check_minimum_macos <dir>: no Mach-O file below dir asks for a newer macOS
# than MIN_MACOS -- one built against the SDK's own version (an empty
# deployment target) would not start on an older macOS
check_minimum_macos() {
  local too_new
  too_new="$( macho_files "$1" | while read -r binary; do
    otool -l "$binary" | awk '/LC_BUILD_VERSION/ { found = 1 } found && $1 == "minos" { print $2; found = 0 }' | sort -u | while read -r minos; do
      if awk -v a="$minos" -v b="$MIN_MACOS" 'BEGIN { split( a, x, "." ); split( b, y, "." ); exit !( x[1] + 0 > y[1] + 0 || ( x[1] + 0 == y[1] + 0 && x[2] + 0 > y[2] + 0 ) ) }'; then
        echo "$binary: macOS $minos"
      fi
    done
  done )"
  [ -z "$too_new" ] || { echo "$too_new" >&2; die "$( basename "$1" ) asks for a newer macOS than $MIN_MACOS"; }
}

# check_tree <dir>: nothing may point outside the package (another machine
# has no such path)
check_tree() {
  local leaks
  leaks="$( macho_files "$1" | while read -r binary; do
    otool -L "$binary" | awk '/^\t/ { print $1 }' | { grep -E '^/(Users|opt|usr/local|Applications)' || true; } | sed "s|^|$binary: |"
    otool -l "$binary" | awk '/LC_RPATH/ { getline; getline; print $2 }' | { grep -E '^/' || true; } | sed "s|^|$binary: rpath |"
  done )"
  [ -z "$leaks" ] || { echo "$leaks" >&2; die "$( basename "$1" ) refers to paths outside itself"; }
}

# sign_libraries <dir>...: every dylib below each dir, then every framework
# in <dir>/*.framework, inside out
sign_libraries() {
  local dir framework
  for dir in "$@"; do
    find "$dir" -type f -name '*.dylib' -print0 | xargs -0 -n 1 "${CODESIGN[@]}" > /dev/null 2>&1 \
      || die "codesign failed on a library below $dir"
    for framework in "$dir"/*.framework; do
      [ -e "$framework" ] || continue
      "${CODESIGN[@]}" "$framework" > /dev/null 2>&1 || die "codesign failed on $( basename "$framework" )"
    done
  done
}

# notarize <file>: sends it to Apple's notary service and waits; dies
# unless accepted, with Apple's log
notarize() {
  local status submission
  log "notarizing $( basename "$1" ) with $NOTARY_WHAT (Apple's service, usually a few minutes)"
  xcrun notarytool submit "$1" "${NOTARY_AUTH[@]}" --wait --output-format plist > "$WORK_DIR/notary.plist" \
    || die "notarytool failed with $NOTARY_WHAT"
  status="$( /usr/libexec/PlistBuddy -c 'Print :status' "$WORK_DIR/notary.plist" )"
  submission="$( /usr/libexec/PlistBuddy -c 'Print :id' "$WORK_DIR/notary.plist" )"
  if [ "$status" != "Accepted" ]; then
    xcrun notarytool log "$submission" "${NOTARY_AUTH[@]}" >&2 || true
    die "notarization $status (submission $submission, log above)"
  fi
  log "notarized (submission $submission)"
}

# apply_plugin_policy <PlugIns folder> <key>: the Qt plugins macdeployqt laid
# down made exactly what the plugin policy allows the package
# (cmake/BeebeepPluginPolicy.cmake, which says why each is there):
# macdeployqt has no selection of its own. Before anything is signed.
apply_plugin_policy() {
  cmake -DBEEBEEP_PLUGIN_POLICY_APPLY="$1" -DBEEBEEP_PLUGIN_POLICY_KEY="$2" -DBEEBEEP_QT_PLUGINS="$QT_DIR/plugins" \
    -P "$REPO_DIR/cmake/BeebeepPluginPolicy.cmake" > "$WORK_DIR/plugin-policy-$2.log" 2>&1 \
    || { cat "$WORK_DIR/plugin-policy-$2.log" >&2; die "the plugin policy could not be applied to $1"; }
}

# ------------------------------------------------------------------------------
# 2. The client: BeeBEEP.app in a disk image
# ------------------------------------------------------------------------------
if wanted dmg; then
  APP="$WORK_DIR/BeeBEEP.app"
  log "staging BeeBEEP.app"
  ditto "$BUILD_DIR/beebeep.app" "$APP"
  [ -f "$APP/Contents/Resources/beebeep.icns" ] || die "the icon is missing from the bundle"
  # The permission texts in every language the bundle declares; English is
  # the Info.plist's own. A build configured before they existed has none.
  for language in $( plutil -extract CFBundleLocalizations json -o - "$APP/Contents/Info.plist" | tr -d '[]"' | tr ',' '\n' | grep -v '^en$' ); do
    plutil -lint -s "$APP/Contents/Resources/$language.lproj/InfoPlist.strings" > /dev/null 2>&1 \
      || die "$language.lproj/InfoPlist.strings is missing from the bundle or unreadable (configure the build directory again)"
  done
  grep -q '"NSMicrophoneUsageDescription"' "$APP/Contents/Resources/it.lproj/InfoPlist.strings" \
    || die "the Italian permission texts are missing from the bundle"

  # Every QML folder the app and its plugins import from, so macdeployqt
  # deploys each Qt Quick module they use.
  QML_DIRS=( -qmldir="$REPO_DIR/src/qml" )
  for plugin_source in "$REPO_DIR"/src/plugins/*/; do
    if find "$plugin_source" -name '*.qml' | grep -q .; then
      QML_DIRS+=( -qmldir="$plugin_source" )
    fi
  done
  log "macdeployqt BeeBEEP.app"
  "$QT_DIR/bin/macdeployqt" "$APP" "${QML_DIRS[@]}" -always-overwrite > "$WORK_DIR/macdeployqt.log" 2>&1 \
    || { cat "$WORK_DIR/macdeployqt.log" >&2; die "macdeployqt failed"; }
  # **Its ERROR lines are not the verdict**: it complains about the client
  # libraries of the SQL drivers the policy removes below (MySQL,
  # PostgreSQL, ODBC, Mimer); what is left is checked once the bundle is
  # complete -- nothing in it may refer to a path outside it.

  PLUGINS_DIR="$APP/Contents/PlugIns"

  # The policy's plugins and no other: the image formats by name, SQLite
  # alone, no QML debugger, no virtual keyboard; the minimal platform, which
  # --no-gui forces (a console-driven BeeBEEP on a Mac with nobody logged in
  # at the screen). The virtual keyboard's QML module goes with its plugin.
  apply_plugin_policy "$PLUGINS_DIR" macos-client
  find "$APP/Contents/Resources/qml" -maxdepth 2 -name 'VirtualKeyboard' -type d -exec rm -rf {} + 2> /dev/null || true

  # BeeBEEP's own plugins: the library under PlugIns/<name>/, the rest under
  # Resources/plugins/<name>/.
  stage_beebeep_plugin() {
    local name="$1" built="$BUILD_DIR/plugins/$1" library
    library="$( basename "$( ls "$built"/*.dylib )" )"
    mkdir -p "$PLUGINS_DIR/$name" "$APP/Contents/Resources/plugins/$name"
    cp "$built/$library" "$PLUGINS_DIR/$name/"
    ( cd "$built" && find . -type f ! -name '*.dylib' ! -name '*.sig' -print0 | xargs -0 -I{} ditto {} "$APP/Contents/Resources/plugins/$name/{}" )
  }
  for id in $PACKAGED_PLUGINS; do
    stage_beebeep_plugin "$id"
    for file in $( plugin_resource_files "$id" ); do
      [ -f "$APP/Contents/Resources/plugins/$id/$file" ] || die "the $id plugin's $file is missing"
    done
    # Qt's two plugin entry points and nothing else: a library offering the
    # audio libraries' symbols (webrtc's, abseil's, Opus') to the whole process
    # is refused, as deploy_windows.ps1 refuses one.
    exported="$( nm -gUj "$PLUGINS_DIR/$id"/*.dylib | grep '^_' | sort -u | tr '\n' ' ' )" # one list per architecture of a universal one
    [ "$exported" = "_qt_plugin_instance _qt_plugin_query_metadata_v2 " ] \
      || die "the $id plugin exports more than Qt's two entry points: $( echo "$exported" | wc -w | tr -d ' ' ) names"
  done

  # Every library of ours finds Qt inside the bundle only: a plugin library
  # gets the bundle's Frameworks.
  for binary in "$APP/Contents/MacOS/beebeep" "$PLUGINS_DIR"/*/libbeebeep-plugin-*.dylib; do
    drop_build_rpaths "$binary"
  done
  for id in $PACKAGED_PLUGINS; do
    install_name_tool -add_rpath "@loader_path/../../Frameworks" "$PLUGINS_DIR/$id/libbeebeep-plugin-$id.dylib"
  done

  thin_tree "$APP"
  check_tree "$APP"
  check_minimum_macos "$APP"
  cp "$REPO_DIR/LICENSE" "$APP/Contents/Resources/LICENSE"

  # Signing: inside out, BeeBEEP's plugin signature before the seal.
  log "signing the bundle's libraries and frameworks"
  xattr -cr "$APP"
  sign_libraries "$PLUGINS_DIR" "$APP/Contents/Frameworks"

  if [ "$UNSIGNED_PLUGINS" -eq 0 ]; then
    for id in $PACKAGED_PLUGINS; do
      log "signing the $id plugin with BeeBEEP's plugin key"
      library="$PLUGINS_DIR/$id/libbeebeep-plugin-$id.dylib"
      BEEBEEP_PLUGIN_SIGNING_KEY="$SIGNING_KEY" "$SIGN_PLUGIN" sign "$library" > /dev/null
      mv "$library.sig" "$APP/Contents/Resources/plugins/$id/libbeebeep-plugin-$id.dylib.sig"
    done
  fi
  check_plugins "$APP"

  log "sealing BeeBEEP.app"
  "${CODESIGN[@]}" --entitlements "$ENTITLEMENTS" "$APP" > /dev/null 2>&1 || die "codesign failed on the bundle"
  codesign --verify --deep --strict "$APP" 2> "$WORK_DIR/verify.log" || { cat "$WORK_DIR/verify.log" >&2; die "the bundle's signature does not verify"; }

  # The disk image, notarized and stapled.
  DMG_NAME="beebeep-$VERSION-macos-$ARCH.dmg"
  DMG="$OUT_DIR/$DMG_NAME"
  rm -f "$DMG"
  log "creating $DMG_NAME"
  "$DMGBUILD" -s "$SCRIPT_DIR/dmg_settings.py" -D app="$APP" -D background="$DMG_ASSETS/background.tiff" \
    "BeeBEEP $VERSION" "$DMG" > "$WORK_DIR/dmgbuild.log" 2>&1 \
    || { cat "$WORK_DIR/dmgbuild.log" >&2; die "dmgbuild failed"; }
  # A disk image is signed without the hardened runtime, which is for code.
  codesign --force --timestamp --sign "$IDENTITY" "$DMG" > /dev/null 2>&1 || die "codesign failed on the disk image"

  if [ "$NOTARIZE" -eq 1 ]; then
    notarize "$DMG"
    xcrun stapler staple "$DMG" > /dev/null || die "stapling failed"
    spctl --assess --type open --context context:primary-signature "$DMG" 2> /dev/null \
      || die "Gatekeeper does not accept the disk image"
  else
    log "--no-notarize: signed only; Gatekeeper refuses it on another Mac"
  fi

  # The image as it was packed: mounted read-only, the bundle and the
  # plugins checked again.
  MOUNT="$WORK_DIR/mount"
  mkdir -p "$MOUNT"
  hdiutil attach -readonly -nobrowse -mountpoint "$MOUNT" "$DMG" > /dev/null
  trap 'hdiutil detach "$MOUNT" > /dev/null 2>&1 || true' EXIT
  codesign --verify --deep --strict "$MOUNT/BeeBEEP.app" || die "the packed bundle's signature does not verify"
  check_plugins "$MOUNT/BeeBEEP.app"
  if [ "$NOTARIZE" -eq 1 ]; then
    spctl --assess --type execute "$MOUNT/BeeBEEP.app" 2> /dev/null || die "Gatekeeper does not accept the packed bundle"
  fi
  hdiutil detach "$MOUNT" > /dev/null
  trap - EXIT
  log "wrote $DMG ($( du -h "$DMG" | cut -f1 ))"
fi

# ------------------------------------------------------------------------------
# 3. The relay: a folder in a zip
# ------------------------------------------------------------------------------
# **A folder, not a bundle**: the relay is a command-line program, run in a
# terminal or by launchd, never from the Dock. macdeployqt works on bundles
# only, so it deploys into a throwaway one whose Frameworks/ and PlugIns/
# are then laid beside the executable, qt.conf pointing Qt at PlugIns/.
# **The relay has no window**: no platform, style, image or input plugin.
if wanted relay; then
  RELAY_NAME="beebeep-relay-$VERSION-macos-$ARCH"
  RELAY_ROOT="$WORK_DIR/relay/$RELAY_NAME"
  RELAY_BUNDLE="$WORK_DIR/relay-bundle/beebeep-relay.app"
  log "staging $RELAY_NAME"
  mkdir -p "$RELAY_BUNDLE/Contents/MacOS" "$RELAY_ROOT"
  cp "$BUILD_DIR/beebeep-relay" "$RELAY_BUNDLE/Contents/MacOS/beebeep-relay"
  log "macdeployqt beebeep-relay"
  "$QT_DIR/bin/macdeployqt" "$RELAY_BUNDLE" -always-overwrite > "$WORK_DIR/macdeployqt-relay.log" 2>&1 \
    || { cat "$WORK_DIR/macdeployqt-relay.log" >&2; die "macdeployqt failed on the relay"; }

  mv "$RELAY_BUNDLE/Contents/MacOS/beebeep-relay" "$RELAY_ROOT/beebeep-relay"
  mv "$RELAY_BUNDLE/Contents/Frameworks" "$RELAY_ROOT/Frameworks"
  mv "$RELAY_BUNDLE/Contents/PlugIns" "$RELAY_ROOT/PlugIns"
  rm -rf "$WORK_DIR/relay-bundle"
  apply_plugin_policy "$RELAY_ROOT/PlugIns" macos-relay
  printf '[Paths]\nPlugins = PlugIns\n' > "$RELAY_ROOT/qt.conf"

  # The executable finds Qt in Frameworks/ beside it -- its only run path;
  # Qt's plugins find it through the executable's, as in the bundle.
  for rpath in $( otool -l "$RELAY_ROOT/beebeep-relay" | awk '/LC_RPATH/ { getline; getline; print $2 }' | sort -u ); do # once each, as drop_build_rpaths
    install_name_tool -delete_rpath "$rpath" "$RELAY_ROOT/beebeep-relay" 2> /dev/null # "invalidates the signature": signed below
  done
  install_name_tool -add_rpath "@executable_path/Frameworks" "$RELAY_ROOT/beebeep-relay" 2> /dev/null
  otool -s __TEXT __info_plist "$RELAY_ROOT/beebeep-relay" | grep -q . \
    || die "the relay has no Info.plist linked in (configure the build directory again)"

  thin_tree "$RELAY_ROOT"
  check_tree "$RELAY_ROOT"
  check_minimum_macos "$RELAY_ROOT"

  cp "$REPO_DIR/LICENSE" "$RELAY_ROOT/LICENSE"
  cp "$REPO_DIR/assets/macos/net.beebeep.relay.plist" "$RELAY_ROOT/net.beebeep.relay.plist"
  cat > "$RELAY_ROOT/README-MACOS.txt" <<EOF
BeeBEEP relay $VERSION for macOS ($ARCH), macOS 14.4 or newer

The BeeBEEP node without a window, for a server: it relays end-to-end
encrypted messages between peers that cannot reach each other directly,
reading none of them. Run ./beebeep-relay --help for its options. Qt 6.12
comes with it in Frameworks/ and PlugIns/: keep the folder whole, and
move it as one (ditto, or the Finder).

The first run asks macOS for the local network (Privacy & Security >
Local Network), and Bluetooth when it is used; a run from a terminal asks
on behalf of the terminal.

Its data: the --data-folder you give it, or the usual per-user folder.
Unattended, give it --secret-file with the master secret that unlocks its
keys; otherwise it keeps that secret in the user's login keychain.

As a service: net.beebeep.relay.plist is a launchd daemon; its header says
how to install the folder, write the master secret and load it.

Allow the network port (TCP 6475, and UDP 36475 for discovery on a LAN)
in the Mac's firewall if it is on.
EOF

  log "signing the relay"
  xattr -cr "$RELAY_ROOT"
  sign_libraries "$RELAY_ROOT/PlugIns" "$RELAY_ROOT/Frameworks"
  "${CODESIGN[@]}" "$RELAY_ROOT/beebeep-relay" > /dev/null 2>&1 || die "codesign failed on the relay"
  codesign --verify --strict "$RELAY_ROOT/beebeep-relay" || die "the relay's signature does not verify"
  [ "$( codesign -dv "$RELAY_ROOT/beebeep-relay" 2>&1 | sed -n 's/^Identifier=//p' )" = "net.beebeep.relay" ] \
    || die "the relay is not signed as net.beebeep.relay"

  RELAY_ZIP="$OUT_DIR/$RELAY_NAME.zip"
  rm -f "$RELAY_ZIP"
  ditto -c -k --keepParent "$RELAY_ROOT" "$RELAY_ZIP"
  if [ "$NOTARIZE" -eq 1 ]; then
    # A zip cannot carry the ticket: Gatekeeper asks Apple for it on the
    # first run of a downloaded copy.
    notarize "$RELAY_ZIP"
  else
    log "--no-notarize: signed only; Gatekeeper refuses a downloaded copy"
  fi

  # The zip as it was packed: unpacked again, signed and runnable.
  CHECK="$WORK_DIR/check-relay"
  rm -rf "$CHECK"
  mkdir -p "$CHECK"
  ditto -x -k "$RELAY_ZIP" "$CHECK"
  codesign --verify --strict "$CHECK/$RELAY_NAME/beebeep-relay" || die "the packed relay's signature does not verify"
  "$CHECK/$RELAY_NAME/beebeep-relay" --version > /dev/null || die "the packed relay does not start"
  rm -rf "$CHECK"
  log "wrote $RELAY_ZIP ($( du -h "$RELAY_ZIP" | cut -f1 ))"
fi
