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
# Builds the iOS package for the App Store and TestFlight from one Release
# build:
#
#   beebeep-<version>-<build>-ios.xcarchive   the archive, its dSYMs inside
#   beebeep-<version>-<build>-ios.ipa         signed "Apple Distribution",
#                                             what App Store Connect takes
#
# **The build number is the one BeeBEEP shows at start**: the commit count
# of the tree (BUILD_NUMBER.txt when the tree carries one, as the public
# export does), written into CFBundleVersion. App Store Connect refuses a
# second upload with the same one, so a new upload needs a new commit; the
# version (Version.txt) stays CFBundleShortVersionString. The same commit
# uploaded again (an upload cut off, a signing or profile problem on
# Apple's side) takes --retry N: CFBundleVersion <build>.N, which Apple
# orders after <build> and before <build + 1>. A tree with
# uncommitted changes is refused for an upload: its number would name
# other code.
#
# Signing is Xcode's automatic signing for the team: the archive with the
# development certificate, the export re-signed "Apple Distribution" with
# an App Store profile Xcode makes or updates (-allowProvisioningUpdates).
# **Deliberately through the Apple ID in Xcode's accounts, never an App
# Store Connect API key**: with a key Xcode signs in the cloud, which a key
# of role Developer may not ("Cloud signing permission error"); the Apple
# ID uses the Apple Distribution certificate in this Mac's keychain.
#
# Usage:
#   scripts/deploy_ios.sh --qt ~/Qt/6.12.1/ios [--team ID] [--build-dir DIR] [--out DIR]
#                         [--openssl-dir DIR] [--skip-build] [--upload] [--retry N]
#
# --qt: the Qt 6.12 iOS device kit (default $BEEBEEP_QT_IOS_DIR).
# --team: the Apple team (default $BEEBEEP_IOS_DEVELOPMENT_TEAM); required.
# --upload: also sends the archive to App Store Connect, where it appears
# in TestFlight after Apple's processing. Without it nothing leaves this Mac.
# --retry: the Nth upload of the same commit (1, 2, ...), when App Store
# Connect has refused the build number as already used.
# --skip-build: exports again from the archive already in --out.
#
# Defaults: build/deploy-ios-release (an Xcode project, its own directory),
# build/deploy-ios-packages (the packages), the static OpenSSL of
# scripts/build_openssl_apple.sh in ~/Sources/openssl-apple/openssl-3.5.8
# ($BEEBEEP_OPENSSL_APPLE_DIR). Needs cmake, Xcode and its command line
# tools.
#
# ######################################################################

set -euo pipefail
umask 022

SCRIPT_DIR="$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )"
REPO_DIR="$( dirname "$SCRIPT_DIR" )"
VERSION="$( tr -d '[:space:]' < "$REPO_DIR/Version.txt" )"

QT_DIR="${BEEBEEP_QT_IOS_DIR:-}"
TEAM="${BEEBEEP_IOS_DEVELOPMENT_TEAM:-}"
BUILD_DIR="$REPO_DIR/build/deploy-ios-release"
OUT_DIR="$REPO_DIR/build/deploy-ios-packages"
OPENSSL_DIR="${BEEBEEP_OPENSSL_APPLE_DIR:-$HOME/Sources/openssl-apple/openssl-3.5.8}"
SKIP_BUILD=0
UPLOAD=0
RETRY=""

while [ $# -gt 0 ]; do
  case "$1" in
    --qt) QT_DIR="$2"; shift 2 ;;
    --team) TEAM="$2"; shift 2 ;;
    --build-dir) BUILD_DIR="$2"; shift 2 ;;
    --out) OUT_DIR="$2"; shift 2 ;;
    --openssl-dir) OPENSSL_DIR="$2"; shift 2 ;;
    --skip-build) SKIP_BUILD=1; shift ;;
    --upload) UPLOAD=1; shift ;;
    --retry) RETRY="$2"; shift 2 ;;
    -h|--help) sed -n '26,68p' "$0"; exit 0 ;;
    *) echo "Unknown option: $1" >&2; exit 2 ;;
  esac
done

# Every path option made absolute: xcodebuild runs from other folders.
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

log() { echo "[deploy_ios] $*"; }
die() { echo "[deploy_ios] ERROR: $*" >&2; exit 1; }

[ "$(uname -s)" = "Darwin" ] || die "macOS only"
[ -n "$QT_DIR" ] && [ -x "$QT_DIR/bin/qt-cmake" ] || die "--qt must point at a Qt 6.12 iOS device kit (its bin/qt-cmake)"
[ -n "$TEAM" ] || die "no Apple team: --team or \$BEEBEEP_IOS_DEVELOPMENT_TEAM"
command -v xcodebuild > /dev/null || die "xcodebuild is needed (Xcode)"

# The build number BeeBEEP shows at start, found as GenerateVersionInfo.cmake
# finds it: the stamp first, else the commit count of the git tracking the tree.
# The dirty check's pathspec, shared with GenerateVersionInfo.cmake (a generated .qm is left out: the file says why).
DIRTY_PATHSPEC=()
while IFS= read -r spec_line || [ -n "$spec_line" ]; do
  spec_line="${spec_line%$'\r'}"
  case "$spec_line" in ''|'#'*) ;; *) DIRTY_PATHSPEC+=( "$spec_line" ) ;; esac
done < "$REPO_DIR/cmake/DirtyCheckPathspec.txt"
BUILD_NUMBER=""
DIRTY=0
if [ -f "$REPO_DIR/BUILD_NUMBER.txt" ]; then
  BUILD_NUMBER="$( sed -n 's/^build_number=\([1-9][0-9]*\)$/\1/p' "$REPO_DIR/BUILD_NUMBER.txt" )"
  [ -n "$BUILD_NUMBER" ] || die "BUILD_NUMBER.txt holds no build_number=<digits> line"
fi
if git -C "$REPO_DIR" ls-files --error-unmatch -- CMakeLists.txt > /dev/null 2>&1; then
  [ -n "$BUILD_NUMBER" ] || BUILD_NUMBER="$( git -C "$REPO_DIR" rev-list --count HEAD )"
  [ -z "$( git -C "$REPO_DIR" status --porcelain -- "${DIRTY_PATHSPEC[@]}" )" ] || DIRTY=1
fi
[ -n "$BUILD_NUMBER" ] || die "no build number: neither BUILD_NUMBER.txt nor a git checkout"
if [ -n "$RETRY" ]; then
  [[ "$RETRY" =~ ^[1-9][0-9]*$ ]] || die "--retry takes 1, 2, ..."
  BUILD_NUMBER="$BUILD_NUMBER.$RETRY"
fi
if [ "$DIRTY" -eq 1 ]; then
  [ "$UPLOAD" -eq 0 ] || die "uncommitted changes: build $BUILD_NUMBER would name other code (commit first)"
  log "WARNING: uncommitted changes -- a local trial, never for the store"
fi

NAME="beebeep-$VERSION-$BUILD_NUMBER-ios"
ARCHIVE="$OUT_DIR/$NAME.xcarchive"
mkdir -p "$OUT_DIR" "$BUILD_DIR"

# ------------------------------------------------------------------------------
# 1. The archive
# ------------------------------------------------------------------------------
if [ "$SKIP_BUILD" -eq 0 ]; then
  log "configuring $BUILD_DIR (Xcode, build $BUILD_NUMBER)"
  "$QT_DIR/bin/qt-cmake" -S "$REPO_DIR" -B "$BUILD_DIR" -G Xcode \
    -DBEEBEEP_OPENSSL_APPLE_DIR="$OPENSSL_DIR" -DBEEBEEP_IOS_DEVELOPMENT_TEAM="$TEAM" \
    -DBEEBEEP_APPLE_BUILD_NUMBER="$BUILD_NUMBER" \
    > "$BUILD_DIR/configure.log" 2>&1 || { tail -30 "$BUILD_DIR/configure.log" >&2; die "configure failed ($BUILD_DIR/configure.log)"; }
  PROJECT="$( find "$BUILD_DIR" -maxdepth 1 -name '*.xcodeproj' | head -1 )"
  [ -n "$PROJECT" ] || die "no Xcode project in $BUILD_DIR"
  log "archiving into $ARCHIVE (Release)"
  rm -rf "$ARCHIVE"
  xcodebuild -project "$PROJECT" -scheme beebeep -configuration Release \
    -destination 'generic/platform=iOS' -archivePath "$ARCHIVE" \
    -allowProvisioningUpdates archive \
    > "$BUILD_DIR/archive.log" 2>&1 || { grep -E 'error:|BUILD FAILED|ARCHIVE FAILED' "$BUILD_DIR/archive.log" | head -20 >&2; die "the archive failed ($BUILD_DIR/archive.log)"; }
fi
[ -d "$ARCHIVE" ] || die "no archive at $ARCHIVE"

# An archive without an application inside is Xcode's "generic archive",
# which no export accepts.
APP="$ARCHIVE/Products/Applications/beebeep.app"
[ -d "$APP" ] || die "the archive holds no Products/Applications/beebeep.app"
ARCHIVED_BUILD="$( /usr/libexec/PlistBuddy -c 'Print :CFBundleVersion' "$APP/Info.plist" )"
ARCHIVED_VERSION="$( /usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' "$APP/Info.plist" )"
[ "$ARCHIVED_BUILD" = "$BUILD_NUMBER" ] || die "the archive's CFBundleVersion is $ARCHIVED_BUILD, not $BUILD_NUMBER"
[ "$ARCHIVED_VERSION" = "$VERSION" ] || die "the archive's version is $ARCHIVED_VERSION, not $VERSION"

# ------------------------------------------------------------------------------
# 2. The export: the .ipa, and with --upload App Store Connect
# ------------------------------------------------------------------------------
# **Deliberately manageAppVersionAndBuildNumber false**: Xcode would raise
# the build number on its own, and BeeBEEP's would no longer name the commit.
export_archive() {
  local destination="$1" export_dir="$2" options="$2/ExportOptions.plist"
  rm -rf "$export_dir"
  mkdir -p "$export_dir"
  cat > "$options" << EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>method</key><string>app-store-connect</string>
  <key>destination</key><string>$destination</string>
  <key>teamID</key><string>$TEAM</string>
  <key>signingStyle</key><string>automatic</string>
  <key>uploadSymbols</key><true/>
  <key>manageAppVersionAndBuildNumber</key><false/>
</dict>
</plist>
EOF
  xcodebuild -exportArchive -archivePath "$ARCHIVE" -exportPath "$export_dir" \
    -exportOptionsPlist "$options" -allowProvisioningUpdates \
    > "$export_dir/export.log" 2>&1 || { grep -E 'error:|EXPORT FAILED' "$export_dir/export.log" | head -20 >&2; die "the export ($destination) failed ($export_dir/export.log)"; }
}

log "exporting the .ipa"
EXPORT_DIR="$OUT_DIR/$NAME-export"
export_archive export "$EXPORT_DIR"
IPA_FOUND="$( find "$EXPORT_DIR" -maxdepth 1 -name '*.ipa' | head -1 )"
[ -n "$IPA_FOUND" ] || die "the export wrote no .ipa ($EXPORT_DIR)"
IPA="$OUT_DIR/$NAME.ipa"
mv -f "$IPA_FOUND" "$IPA"

# The signature the store sees: Apple Distribution, this team.
CHECK_DIR="$EXPORT_DIR/check"
mkdir -p "$CHECK_DIR"
unzip -q -o "$IPA" -d "$CHECK_DIR"
SIGNED_APP="$( find "$CHECK_DIR/Payload" -maxdepth 1 -name '*.app' | head -1 )"
[ -n "$SIGNED_APP" ] || die "the .ipa holds no Payload/*.app"
codesign --verify --deep --strict "$SIGNED_APP" || die "the .ipa's signature does not verify"
AUTHORITY="$( codesign -dvv "$SIGNED_APP" 2>&1 | sed -n 's/^Authority=//p' | head -1 )"
case "$AUTHORITY" in
  "Apple Distribution:"*"($TEAM)") ;;
  *) die "the .ipa is signed by \"$AUTHORITY\", not Apple Distribution of $TEAM" ;;
esac
rm -rf "$CHECK_DIR"
log "$IPA: $VERSION ($BUILD_NUMBER), signed by $AUTHORITY"

if [ "$UPLOAD" -eq 1 ]; then
  log "uploading build $BUILD_NUMBER to App Store Connect"
  export_archive upload "$OUT_DIR/$NAME-upload"
  log "uploaded: TestFlight shows it once Apple has processed it"
fi
log "done: $OUT_DIR"
