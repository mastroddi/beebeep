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
# Builds the Linux packages from one Release build and one
# `cmake --install` tree (the root CMakeLists.txt's "Install layout" block):
#
#   beebeep-<version>-linux-x86_64.tar.gz   the client's tree, run in place
#   beebeep-relay-<version>-linux-x86_64.tar.gz
#                                           the relay's tree and its unit
#   beebeep_<version>-1_amd64.deb           the client: its tree in
#                                           /usr/lib/beebeep, /usr/bin entry,
#                                           the desktop entry and icons
#                                           under /usr/share
#   beebeep-relay_<version>-1_amd64.deb     the relay: its own tree in
#                                           /usr/lib/beebeep-relay, its
#                                           /usr/bin entry and systemd unit
#   BeeBEEP-<version>-x86_64.AppImage       the client only, with the
#                                           system libraries a distribution
#                                           may lack
#   beebeep-<version>-symbols-linux-x86_64.tar.gz
#                                           for us, never a download: what
#                                           reads a crash of these binaries
#
# **The relay is a product of its own**, never inside the client's package:
# a tar.gz and a deb apart, each a complete tree.
#
# **The call and screen share plugins are in every client package**,
# plugins/call/ and plugins/screenshare/, signed here over the stripped bytes
# the package carries with the key $BEEBEEP_PLUGIN_SIGNING_KEY names (default
# ~/.config/beebeep/plugin-signing-key.pem); no key, no packages: a package
# whose calls or screen sharing silently do not load is what this refuses to
# make. Each staged tree and each packed archive is checked against the
# public key compiled into BeeBEEP (sdk/sign_plugin.sh verify-embedded).
#
# Usage:
#   scripts/deploy_linux.sh --qt ~/Qt/6.12.1/gcc_64 [--build-dir DIR]
#                           [--out DIR] [--skip-build] [--only tar|deb|appimage]
#                           [--unsigned-plugins] [--maintainer "Name <email>"]
#                           [--allow-dirty]
#
# --unsigned-plugins: CI's build proof only, NEVER for distribution -- the
# packages are built and checked but their plugins are left unsigned, and
# every normal installation refuses an unsigned plugin (no calls, no screen
# sharing). They go into <out>/unsigned-plugins-NOT-FOR-DISTRIBUTION/.
# --allow-dirty: a local trial from uncommitted changes, NEVER for
# distribution. Without it a tree with uncommitted changes is refused: the
# binary would hold code its commit does not (its start line and --version
# say "+dirty").
#
# Defaults: build/deploy-linux-release (the Release configure, its own
# directory), build/deploy-linux-packages (the packages). The AppImage
# tools are downloaded once into <build dir>/tools, pinned by version and
# SHA-256. Needs cmake, ninja, dpkg-deb, dpkg-shlibdeps, objdump, objcopy,
# readelf, curl, openssl 3.
#
# The packages run on the system they were built on and newer: the release
# packages are built on Ubuntu 22.04 by scripts/deploy_linux_ubuntu2204.sh,
# which runs this script there.
#
# **Deliberately not dpkg-buildpackage**: the deb repackages the tree this
# script already built and checked, so the artifacts carry the very
# same binaries; there is no source package to publish.

set -euo pipefail
umask 022

SCRIPT_DIR="$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )"
REPO_DIR="$( dirname "$SCRIPT_DIR" )"
VERSION="$( tr -d '[:space:]' < "$REPO_DIR/Version.txt" )"
DEB_REVISION="1"
MAINTAINER="${BEEBEEP_PACKAGE_MAINTAINER:-}"

QT_DIR="${BEEBEEP_QT_DIR:-}"
BUILD_DIR="$REPO_DIR/build/deploy-linux-release"
OUT_DIR="$REPO_DIR/build/deploy-linux-packages"
SKIP_BUILD=0
ONLY=""
UNSIGNED_PLUGINS=0
ALLOW_DIRTY=0
SIGNING_KEY="${BEEBEEP_PLUGIN_SIGNING_KEY:-$HOME/.config/beebeep/plugin-signing-key.pem}"
SIGN_PLUGIN="$REPO_DIR/sdk/sign_plugin.sh"

# Pinned tools for the AppImage.
APPIMAGETOOL_URL="https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage"
APPIMAGETOOL_SHA256="ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0"
RUNTIME_URL="https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64"
RUNTIME_SHA256="2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d"
EXCLUDELIST_URL="https://raw.githubusercontent.com/AppImageCommunity/pkg2appimage/15a64c20dc23a0154622ba25829364323903b6b5/excludelist"
EXCLUDELIST_SHA256="50db0f894f34b169c47a5cbc0c17dbab61e9edebca5bc8269a1e6ac1bf4bdad9"
PATCHELF_URL="https://github.com/NixOS/patchelf/releases/download/0.19.1/patchelf-0.19.1-x86_64.tar.gz"
PATCHELF_SHA256="a6818fef80128fb354423234ecacdcca3e993913d774e5d8346bc63f70fed4cf"

while [ $# -gt 0 ]; do
  case "$1" in
    --qt) QT_DIR="$2"; shift 2 ;;
    --build-dir) BUILD_DIR="$2"; shift 2 ;;
    --out) OUT_DIR="$2"; shift 2 ;;
    --skip-build) SKIP_BUILD=1; shift ;;
    --only) ONLY="$2"; shift 2 ;;
    --maintainer) MAINTAINER="$2"; shift 2 ;;
    --unsigned-plugins) UNSIGNED_PLUGINS=1; shift ;;
    --allow-dirty) ALLOW_DIRTY=1; shift ;;
    -h|--help) sed -n '26,81p' "$0"; exit 0 ;;
    *) echo "Unknown option: $1" >&2; exit 2 ;;
  esac
done
if [ -z "$MAINTAINER" ]; then
  echo "deploy_linux.sh: name the packager: --maintainer \"Name <email>\" or BEEBEEP_PACKAGE_MAINTAINER" >&2
  exit 1
fi

log() { echo "[deploy_linux] $*"; }
die() { echo "[deploy_linux] ERROR: $*" >&2; exit 1; }
wanted() { [ -z "$ONLY" ] || [ "$ONLY" = "$1" ]; }

[ "$(uname -m)" = "x86_64" ] || die "x86_64 only for now"
if [ "$SKIP_BUILD" -eq 0 ]; then
  [ -n "$QT_DIR" ] && [ -f "$QT_DIR/lib/cmake/Qt6/Qt6Config.cmake" ] || die "--qt must point at a Qt 6.12 gcc_64 folder"
fi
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
  # The paths themselves, so a refusal on a machine nobody can look into (a CI runner) says what it saw.
  git -C "$REPO_DIR" status --porcelain -- "${DIRTY_PATHSPEC[@]}" | head -20 | sed 's/^/[deploy_linux]   /' >&2
  [ "$ALLOW_DIRTY" -eq 1 ] || die "uncommitted changes in $REPO_DIR: the package would name a commit it is not (commit first, or --allow-dirty for a trial never distributed)"
  log "WARNING: uncommitted changes -- a local trial, never for distribution (the binary says +dirty)"
fi
# Before anything is built: without the key the packages could not carry their plugins.
if [ "$UNSIGNED_PLUGINS" -eq 1 ]; then
  OUT_DIR="$OUT_DIR/unsigned-plugins-NOT-FOR-DISTRIBUTION"
  log "--unsigned-plugins: a build proof, NEVER for distribution -- every normal installation refuses the unsigned plugins"
else
  [ -f "$SIGNING_KEY" ] || die "the plugins cannot be signed: no key at $SIGNING_KEY (BEEBEEP_PLUGIN_SIGNING_KEY names another)"
fi

WORK_DIR="$BUILD_DIR/deploy-work"
TOOLS_DIR="$BUILD_DIR/tools"
mkdir -p "$OUT_DIR" "$TOOLS_DIR"
rm -rf "$WORK_DIR"
mkdir -p "$WORK_DIR"

# ------------------------------------------------------------------------------
# 1. The Release build and the install tree
# ------------------------------------------------------------------------------
if [ "$SKIP_BUILD" -eq 0 ]; then
  log "configuring $BUILD_DIR (Release)"
  cmake -S "$REPO_DIR" -B "$BUILD_DIR" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$QT_DIR" -DBEEBEEP_REQUIRE_AUDIO_LIBS=ON \
    -DCMAKE_CXX_FLAGS=-g1 -DCMAKE_EXE_LINKER_FLAGS=-Wl,--build-id -DCMAKE_SHARED_LINKER_FLAGS=-Wl,--build-id > "$WORK_DIR/../configure.log"
  log "building beebeep, beebeep-relay and the plugins"
  cmake --build "$BUILD_DIR" --target beebeep beebeep-relay beebeep-plugin-call beebeep-plugin-screenshare > "$WORK_DIR/../build.log"
fi

# elf_files <dir>: every ELF file below dir
elf_files() {
  find "$1" -type f \( -name '*.so*' -o -perm -u+x \) -exec sh -c 'head -c4 "$1" | grep -q ELF' _ {} \; -print | sort
}

# load_misaligned <elf>: prints the first LOAD segment whose file offset and
# address differ modulo the page size, and succeeds; fails when there is none.
# The dynamic loader refuses such a file ("ELF load command address/offset
# not page-aligned"), so a library carrying one never loads.
load_misaligned() {
  local type offset vaddr rest
  while read -r type offset vaddr rest; do
    [ "$type" = LOAD ] || continue
    if (( offset % 4096 != vaddr % 4096 )); then
      echo "offset $offset, address $vaddr"
      return 0
    fi
  done < <( readelf -lW "$1" 2> /dev/null )
  return 1
}

# strip_elf_files <dir>: strip --strip-unneeded on every ELF file below dir.
# **Deliberately keeps a file unstripped when the strip would misalign it**:
# an older binutils (2.38, the one of Ubuntu 22.04) rewrites the segments of a library
# that patchelf has already edited -- Qt's own FFmpeg libraries -- into a
# layout the loader refuses, and Qt Multimedia then finds no backend.
strip_elf_files() {
  local elf elfs
  mapfile -t elfs < <( elf_files "$1" )
  for elf in "${elfs[@]}"; do
    cp -p "$elf" "$elf.unstripped"
    strip --strip-unneeded "$elf"
    if load_misaligned "$elf" > /dev/null; then
      mv -f "$elf.unstripped" "$elf"
      log "  kept $( basename "$elf" ) unstripped: the strip would misalign its LOAD segments"
    else
      rm -f "$elf.unstripped"
    fi
  done
}

# drop_unused_needed <dir> <library>: removes the NEEDED entry for <library>
# from every ELF file of <dir>/lib that takes no symbol from it, then fails
# the build if one still needs it so, read again through objdump -- a
# readelf that printed its table otherwise must never let the step pass
# doing nothing; fails on such a file
# elsewhere (a signed plugin, which the edit would break). **One library
# family, one side**: Qt's libQt6Network needs libbrotlicommon without
# calling it (it calls only libbrotlidec). Where a host library loads first
# and pulls the host's libbrotlidec in -- Arch's libcrypto.so.3, its
# freetype --, Qt6Network reused that one by name and loaded our older
# libbrotlicommon beside it: "undefined symbol:
# BrotliSharedDictionaryDestroyInstance", no start. Reached only through
# libbrotlidec, libbrotlicommon always comes from the side its decoder came
# from. Nothing to do where the image does not bundle <library>.
drop_unused_needed() {
  local dir="$1" library="$2" provided elf pass
  if [ ! -e "$dir/lib/$library" ]; then
    log "$library not bundled: no NEEDED entry to drop"
    return 0
  fi
  provided="$( nm -D --defined-only "$dir/lib/$library" | awk 'NF { print $NF }' | sed 's/@.*//' | sort -u )"
  for pass in drop check; do
    while IFS= read -r elf; do
      [ "$elf" = "$dir/lib/$library" ] && continue
      # Each pass reads NEEDED its own way (readelf, then objdump): one tool printing it otherwise never hides it twice.
      if [ "$pass" = drop ]; then
        readelf -d "$elf" | awk -v lib="[$library]" '/\(NEEDED\)/ && $NF == lib { found = 1 } END { exit !found }' || continue
      else
        objdump -p "$elf" | awk -v lib="$library" '$1 == "NEEDED" && $2 == lib { found = 1 } END { exit !found }' || continue
      fi
      if nm -D --undefined-only "$elf" | awk 'NF { print $NF }' | sed 's/@.*//' | sort -u | comm -12 - <( printf '%s\n' "$provided" ) | grep -q .; then
        continue
      fi
      case "$pass:$elf" in
        "drop:$dir/lib/"*) "$PATCHELF" --remove-needed "$library" "$elf" ;;
        check:*) die "$elf still needs $library without using it" ;;
        *) die "$elf needs $library without using it, and is signed: unlink it before signing" ;;
      esac
    done < <( elf_files "$dir" )
  done
}

# check_load_alignment <tree>: no ELF file of a staged tree may carry a LOAD
# segment the loader refuses
check_load_alignment() {
  local elf where
  while read -r elf; do
    if where="$( load_misaligned "$elf" )"; then
      die "$elf has a LOAD segment the loader refuses ($where)"
    fi
  done < <( elf_files "$1" )
}

# symbol_floor <dir> <GLIBC|GLIBCXX>: the newest version of that symbol
# set any ELF file below dir asks for -- the oldest system it runs on is
# the one that provides it
symbol_floor() {
  elf_files "$1" | xargs -r objdump -T 2> /dev/null | grep -o "$2_[0-9.]*" | sort -uV | tail -1
}

# libstdcxx_gcc <GLIBCXX_x>: the GCC whose libstdc++ first provides it
libstdcxx_gcc() {
  case "$1" in
    GLIBCXX_3.4.29) echo "GCC 11" ;;
    GLIBCXX_3.4.30) echo "GCC 12" ;;
    GLIBCXX_3.4.31) echo "GCC 13.1" ;;
    GLIBCXX_3.4.32) echo "GCC 13.2" ;;
    GLIBCXX_3.4.33) echo "GCC 14" ;;
    *) echo "a GCC providing $1" ;;
  esac
}

# check_image_plugins <tree>: every image format plugin the root
# CMakeLists.txt names (BEEBEEP_IMAGE_FORMAT_PLUGINS, written into the build
# directory at configure time) is in the tree; a Qt without one of them
# would otherwise ship a client that silently cannot show those pictures
check_image_plugins() {
  local list_file="$BUILD_DIR/deploy-image-format-plugins.txt" plugin
  [ -f "$list_file" ] || die "$list_file missing: configure the build directory again"
  for plugin in $( tr ';' ' ' < "$list_file" ); do
    [ -f "$1/plugins/imageformats/lib$plugin.so" ] \
      || die "image format plugin $plugin missing from $1 (is its Qt module installed?)"
  done
}

# The plugins every client package carries, each in plugins/<id>/ of the
# tree: the call plugin with the four license texts of the audio libraries
# it holds, the screen share plugin with its manifest (their strings are in
# BeeBEEP's own translations).
PACKAGED_PLUGINS="call screenshare"

# plugin_files <id>: the files plugins/<id>/ must hold
plugin_files() {
  case "$1" in
    call) echo "libbeebeep-plugin-call.so manifest.json licenses/Opus.txt licenses/Ogg.txt licenses/WebRtcAudioProcessing.txt licenses/Abseil.txt" ;;
    screenshare) echo "libbeebeep-plugin-screenshare.so manifest.json" ;;
    *) die "no file list for the plugin $1" ;;
  esac
}

# check_plugins <tree>: every packaged plugin's folder is complete and,
# unless --unsigned-plugins, each library's signature verifies against the
# public key compiled into BeeBEEP -- not the private key's own, which would
# pass a key that BeeBEEP does not know
check_plugins() {
  local id folder file library
  for id in $PACKAGED_PLUGINS; do
    folder="$1/plugins/$id"
    for file in $( plugin_files "$id" ); do
      [ -f "$folder/$file" ] || die "the $id plugin's $file is missing from $1"
    done
    library="$folder/libbeebeep-plugin-$id.so"
    if [ "$UNSIGNED_PLUGINS" -eq 1 ]; then
      [ ! -e "$library.sig" ] || die "an --unsigned-plugins tree holds a signature: $folder"
      continue
    fi
    "$SIGN_PLUGIN" verify-embedded "$library" > /dev/null \
      || die "the $id plugin in $1 does not verify against BeeBEEP's plugin key"
  done
}

# sign_plugins <tree>: signs every packaged plugin's library as staged --
# after the strip, so over the bytes the package carries -- then checks the tree
sign_plugins() {
  local id
  if [ "$UNSIGNED_PLUGINS" -eq 0 ]; then
    for id in $PACKAGED_PLUGINS; do
      BEEBEEP_PLUGIN_SIGNING_KEY="$SIGNING_KEY" "$SIGN_PLUGIN" sign "$1/plugins/$id/libbeebeep-plugin-$id.so" > /dev/null
    done
  fi
  check_plugins "$1"
}

# check_packed_plugins <archive> <path of the tree inside it>: the plugins as
# they were packed, unpacked again into the work folder and checked
check_packed_plugins() {
  local unpacked="$WORK_DIR/check-$( basename "$1" )" id
  local -a members=()
  rm -rf "$unpacked"
  mkdir -p "$unpacked"
  for id in $PACKAGED_PLUGINS; do
    members+=( "$2/plugins/$id" )
  done
  case "$1" in
    *.deb) dpkg-deb -x "$1" "$unpacked" ;;
    *.tar.gz) tar -xzf "$1" -C "$unpacked" "${members[@]}" ;;
  esac
  check_plugins "$unpacked/$2"
  rm -rf "$unpacked"
  log "  the plugins checked in $( basename "$1" )"
}

# install_components <prefix> <destdir> <component...>, then strips what
# `--strip` leaves (it strips only this project's targets: not ICU nor
# qtkeychain, which arrive as runtime dependencies)
install_components() {
  local prefix="$1" destdir="$2"; shift 2
  local component
  for component in "$@"; do
    DESTDIR="$destdir" cmake --install "$BUILD_DIR" --prefix "$prefix" --component "$component" --strip > /dev/null
  done
  strip_elf_files "$destdir$prefix"
  check_load_alignment "$destdir$prefix"
  check_symbols "$destdir$prefix"
}

# drop_webengine <tree>: the client's lean tree, without Qt WebEngine. The
# executable links Qt WebView (libQt6WebView.so.6 and the QtWebView QML
# import stay), and Qt's deployment brings the WebEngine backend with it:
# plugins/webview/libqtwebview_webengine.so, Qt WebEngine (200 MB), Qt
# WebChannel and Qt Positioning with its plugins -- but not the
# QtWebEngineProcess nor the resources WebEngine needs to run. **A backend
# that cannot start is worse than none**: BeeBEEP finds the plugin's file,
# takes the page inside, and the first game fails. Without the backend it
# takes the browser route and says the add-on puts the game inside BeeBEEP.
drop_webengine() {
  local tree="$1" elf
  rm -rf "$tree/plugins/webview" "$tree/plugins/position"
  rm -f "$tree"/lib/libQt6WebEngineCore.so* "$tree"/lib/libQt6WebEngineQuick.so* \
        "$tree"/lib/libQt6WebChannel.so* "$tree"/lib/libQt6WebChannelQuick.so* "$tree"/lib/libQt6Positioning.so*
  [ -f "$tree/lib/libQt6WebView.so.6" ] && [ -f "$tree/qml/QtWebView/qmldir" ] \
    || die "$tree lacks Qt WebView (libQt6WebView.so.6 or the QtWebView QML import): the executable links it"
  while read -r elf; do
    if objdump -p "$elf" 2> /dev/null | grep -qE "NEEDED +libQt6(WebEngine|WebChannel|Positioning)"; then
      die "$elf still needs a library the lean tree does not carry"
    fi
  done < <( elf_files "$tree" )
}

# ------------------------------------------------------------------------------
# The symbols
# ------------------------------------------------------------------------------
# What reads a crash of this build, and a build already out cannot get them
# afterwards. -g1 changes no optimisation; the debug information is copied out
# of the binaries as linked, before anything strips them. **Deliberately -g1**:
# a crash needs function, file and line (inlined calls included), never locals
# or types -- 46 MB for a build instead of 354 MB with -g; dwz (275 MB) and
# compressed sections (350 MB) were measured too. **Never in a package
# and never on a download page**: one archive beside them, for us. A .debug
# file finds its binary by build id, which the strip below keeps: laid out as
# .build-id/<2 hex>/<rest>.debug, gdb and eu-addr2line read it with the
# archive's folder as their debug directory. check_symbols proves each staged
# tree's binaries against it.
SYMBOLS_NAME="beebeep-$VERSION-symbols-linux-x86_64"
SYMBOLS_ROOT="$WORK_DIR/$SYMBOLS_NAME"
OWN_BINARIES=( "$BUILD_DIR/beebeep" "$BUILD_DIR/beebeep-relay" )
for id in $PACKAGED_PLUGINS; do
  OWN_BINARIES+=( "$BUILD_DIR/plugins/$id/libbeebeep-plugin-$id.so" )
done

# build_id <elf>: its GNU build id in hex, empty when it has none
build_id() {
  readelf -n "$1" 2> /dev/null | sed -n 's/^ *Build ID: *\([0-9a-f]*\)$/\1/p' | head -1
}

log "writing $SYMBOLS_NAME"
mkdir -p "$SYMBOLS_ROOT/.build-id"
for binary in "${OWN_BINARIES[@]}"; do
  [ -f "$binary" ] || die "$binary was not built"
  id="$( build_id "$binary" )"
  [ -n "$id" ] || die "$binary has no build id (configure the build directory again)"
  readelf -S "$binary" | grep -q '\.debug_info' || die "$binary has no debug information (configure the build directory again)"
  mkdir -p "$SYMBOLS_ROOT/.build-id/${id:0:2}"
  objcopy --only-keep-debug "$binary" "$SYMBOLS_ROOT/.build-id/${id:0:2}/${id:2}.debug"
  echo "$id $( basename "$binary" )" >> "$SYMBOLS_ROOT/build-ids.txt"
done
tar -czf "$OUT_DIR/$SYMBOLS_NAME.tar.gz" -C "$WORK_DIR" "$SYMBOLS_NAME"

# check_symbols <tree>: every binary of ours in a staged, stripped tree has its
# .debug in the archive, by the same build id
check_symbols() {
  local elf id
  while read -r elf; do
    case "$( basename "$elf" )" in
      beebeep|beebeep-relay|libbeebeep-plugin-*.so) ;;
      *) continue ;;
    esac
    id="$( build_id "$elf" )"
    [ -n "$id" ] && [ -f "$SYMBOLS_ROOT/.build-id/${id:0:2}/${id:2}.debug" ] \
      || die "$elf has no symbols in $SYMBOLS_NAME (build id '${id}')"
  done < <( elf_files "$1" )
}

# ------------------------------------------------------------------------------
# 2. tar.gz: the client's tree and the relay's, each run in place
# ------------------------------------------------------------------------------
# **Two archives, as the deb is two packages**: the relay is a product of its
# own (servers, administrators), not something to hand to every client user.
# The relay's tree is complete (its own Qt in lib/ and plugins/).

# glibc_notes <tree>: sets glibc_floor, glibcxx_floor and oldest_systems for
# the tree, and logs them
glibc_notes() {
  glibc_floor="$( symbol_floor "$1" GLIBC )"
  glibcxx_floor="$( symbol_floor "$1" GLIBCXX )"
  # The systems proven for the release recipe's floor.
  oldest_systems=""
  if [ "$( printf '%s\n' "$glibc_floor" GLIBC_2.35 | sort -V | tail -1 )" = GLIBC_2.35 ] \
     && [ "$( printf '%s\n' "$glibcxx_floor" GLIBCXX_3.4.30 | sort -V | tail -1 )" = GLIBCXX_3.4.30 ]; then
    oldest_systems="Ubuntu 22.04, Debian 12 and later"
  fi
  log "floor: $glibc_floor, $glibcxx_floor${oldest_systems:+ ($oldest_systems)}"
}

if wanted tar; then
  TAR_NAME="beebeep-$VERSION-linux-x86_64"
  TAR_ROOT="$WORK_DIR/tar/$TAR_NAME"
  log "staging $TAR_NAME"
  install_components "$TAR_ROOT" "" app desktop
  drop_webengine "$TAR_ROOT"
  check_image_plugins "$TAR_ROOT"
  sign_plugins "$TAR_ROOT"
  cp "$REPO_DIR/LICENSE" "$TAR_ROOT/LICENSE"
  glibc_notes "$TAR_ROOT"
  cat > "$TAR_ROOT/README-LINUX.txt" <<EOF
BeeBEEP $VERSION for Linux (x86_64)

Run ./beebeep. Qt 6.12 comes with it in lib/, plugins/ and qml/; the
system provides the rest: glibc ${glibc_floor#GLIBC_} and the libstdc++ of
$( libstdcxx_gcc "$glibcxx_floor" ) or newer${oldest_systems:+ ($oldest_systems)}, X11 or Wayland,
fontconfig, OpenSSL 3, D-Bus.

Voice calls and screen sharing come as two plugins: plugins/call/, with
the license texts of the audio libraries inside it, and
plugins/screenshare/. An administrator turns both off with
DisabledCategories=communication in the [Plugins] group of
/etc/beebeep/beebeep.rc. Every option of that file is in
share/doc/beebeep/examples/beebeep-template.rc, commented at its default.

Where your data goes: if this folder is writable, into beebeep-data/
next to the executable (a portable copy, for instance on a USB stick);
otherwise into the per-user folder ~/.config/MarcoMastroddiSW/BeeBEEP
(settings, database and logs).

To add BeeBEEP to your applications menu, copy
share/applications/beebeep.desktop to ~/.local/share/applications/,
change its Exec= line to the full path of ./beebeep, and copy share/icons/
to ~/.local/share/icons/.

The headless node for servers, beebeep-relay, is a separate download.
EOF
  tar -C "$WORK_DIR/tar" -czf "$OUT_DIR/$TAR_NAME.tar.gz" "$TAR_NAME"
  log "wrote $OUT_DIR/$TAR_NAME.tar.gz"
  check_packed_plugins "$OUT_DIR/$TAR_NAME.tar.gz" "$TAR_NAME"

  RELAY_TAR_NAME="beebeep-relay-$VERSION-linux-x86_64"
  RELAY_TAR_ROOT="$WORK_DIR/tar/$RELAY_TAR_NAME"
  log "staging $RELAY_TAR_NAME"
  install_components "$RELAY_TAR_ROOT" "" relay
  install -D -m 0644 "$REPO_DIR/assets/linux/beebeep-relay.service" "$RELAY_TAR_ROOT/beebeep-relay.service"
  cp "$REPO_DIR/LICENSE" "$RELAY_TAR_ROOT/LICENSE"
  glibc_notes "$RELAY_TAR_ROOT"
  cat > "$RELAY_TAR_ROOT/README-LINUX.txt" <<EOF
BeeBEEP relay $VERSION for Linux (x86_64)

The BeeBEEP node without a window, for a server: it relays end-to-end
encrypted messages between peers that cannot reach each other directly,
reading none of them. Run ./beebeep-relay --help for its options. Qt 6.12
comes with it in lib/ and plugins/; the system provides the rest:
glibc ${glibc_floor#GLIBC_} and the libstdc++ of $( libstdcxx_gcc "$glibcxx_floor" ) or newer${oldest_systems:+ ($oldest_systems)},
OpenSSL 3, D-Bus.

As a service: beebeep-relay.service is the systemd unit the deb installs.
Its header says how to write the master secret and enable it; its
ExecStart= names /usr/bin/beebeep-relay, to be changed to the full path
of ./beebeep-relay in this folder.

Allow the network port (TCP 6475, and UDP 36475 for discovery on a LAN)
in the firewall of the machine.
EOF
  tar -C "$WORK_DIR/tar" -czf "$OUT_DIR/$RELAY_TAR_NAME.tar.gz" "$RELAY_TAR_NAME"
  log "wrote $OUT_DIR/$RELAY_TAR_NAME.tar.gz"
fi

# ------------------------------------------------------------------------------
# 3. deb: two packages, the client and the relay
# ------------------------------------------------------------------------------
# build_deb <package> <description tail> <recommends>: packs $DEB_ROOT/<package>
# into $OUT_DIR. The package's own tree is in usr/lib/<package>; the caller
# has laid it down, with its /usr/bin entry and anything else that belongs
# to it, before this runs.
build_deb() {
  local package="$1" description_tail="$2" extra_recommends="$3"
  local root="$DEB_ROOT/$package" lib_dir="usr/lib/$package"
  local deb_name="${package}_${VERSION}-${DEB_REVISION}_amd64.deb"
  mkdir -p "$root/usr/share/doc/$package" "$root/DEBIAN"

  cat > "$root/usr/share/doc/$package/copyright" <<EOF
Format: https://www.debian.org/doc/packaging-manuals/copyright-format/1.0/
Upstream-Name: BeeBEEP
Source: https://www.beebeep.net

Files: *
Copyright: 2010-$(date +%Y) Marco Mastroddi <https://www.marcomastroddi.com>
License: GPL-3.0-only
 On Debian systems, the complete text of the GNU General Public License
 version 3 can be found in "/usr/share/common-licenses/GPL-3".

Files: $lib_dir/lib/* $lib_dir/plugins/* $lib_dir/qml/*
Copyright: The Qt Company Ltd. and other contributors; the FFmpeg and ICU
 authors (libraries Qt ships with)
License: LGPL-3.0-only
 Qt 6.12 under the GNU Lesser General Public License version 3; the full
 texts of every third-party component are shown in BeeBEEP's About screen.
 On Debian systems the LGPL 3 is in "/usr/share/common-licenses/LGPL-3".
EOF
  # The call plugin carries the audio libraries inside its library.
  if [ -d "$root/$lib_dir/plugins/call" ]; then
    cat >> "$root/usr/share/doc/$package/copyright" <<EOF

Files: $lib_dir/plugins/call/*
Copyright: The Xiph.Org Foundation and the other authors of Opus and Ogg;
 the WebRTC project authors and the authors of the code compiled into
 webrtc-audio-processing; the Abseil Authors
License: BSD-3-Clause and Apache-2.0
 Opus, Ogg and webrtc-audio-processing under BSD-style licenses (with the
 notices of further permissively licensed code compiled into
 webrtc-audio-processing), Abseil under the Apache License 2.0; every
 full text is in /$lib_dir/plugins/call/licenses/. On Debian systems the
 Apache License 2.0 is in "/usr/share/common-licenses/Apache-2.0".
EOF
  fi
  # The screen share plugin is BeeBEEP's own code, not Qt's: the plugins/*
  # stanza above would claim it for the LGPL.
  if [ -d "$root/$lib_dir/plugins/screenshare" ]; then
    cat >> "$root/usr/share/doc/$package/copyright" <<EOF

Files: $lib_dir/plugins/screenshare/*
Copyright: 2010-$(date +%Y) Marco Mastroddi <https://www.marcomastroddi.com>
License: GPL-3.0-only
 On Debian systems, the complete text of the GNU General Public License
 version 3 can be found in "/usr/share/common-licenses/GPL-3".
EOF
  fi
  printf '%s (%s-%s) unstable; urgency=low\n\n  * Release %s.\n\n -- %s  %s\n' \
    "$package" "$VERSION" "$DEB_REVISION" "$VERSION" "$MAINTAINER" "$(date -R)" | gzip -9n > "$root/usr/share/doc/$package/changelog.Debian.gz"

  # Dependencies from the ELF files themselves, the bundled Qt left out
  # (-l: private libraries). The GTK platform theme only gives native file
  # dialogs, so its libraries are recommended, not required (the relay's
  # tree has none of it: no window, no dialog).
  local shlibs_dir="$WORK_DIR/deb/shlibs-$package"
  mkdir -p "$shlibs_dir/debian"
  printf 'Source: beebeep\n\nPackage: %s\nArchitecture: amd64\n' "$package" > "$shlibs_dir/debian/control"
  local required_elves gtk_theme="$root/$lib_dir/plugins/platformthemes/libqgtk3.so" gtk_args=()
  mapfile -t required_elves < <( cd "$root" && elf_files "$lib_dir" | grep -v '/platformthemes/libqgtk3.so$' )
  [ -f "$gtk_theme" ] && gtk_args=( -dRecommends "-e$gtk_theme" )
  local shlibs depends recommends
  shlibs="$( cd "$shlibs_dir" && dpkg-shlibdeps -O --ignore-missing-info -l"$root/$lib_dir/lib" \
    -dDepends $(printf -- "-e$root/%s " "${required_elves[@]}") \
    "${gtk_args[@]}" 2> "$WORK_DIR/deb/shlibdeps-$package.log" )"
  depends="$( sed -n 's/^shlibs:Depends=//p' <<< "$shlibs" )"
  recommends="$( sed -n 's/^shlibs:Recommends=//p' <<< "$shlibs" )"
  [ -n "$depends" ] || die "dpkg-shlibdeps found no dependency for $package (see $WORK_DIR/deb/shlibdeps-$package.log)"
  recommends="${extra_recommends}${extra_recommends:+${recommends:+, }}${recommends}"
  # No Ayatana, ever, in either package.
  if grep -qi ayatana <<< "$depends $recommends"; then
    die "an Ayatana package reached Depends or Recommends of $package"
  fi

  local installed_size
  installed_size="$( du -sk --exclude=DEBIAN "$root" | cut -f1 )"
  cat > "$root/DEBIAN/control" <<EOF
Package: $package
Version: $VERSION-$DEB_REVISION
Architecture: amd64
Maintainer: $MAINTAINER
Installed-Size: $installed_size
Depends: $depends
${recommends:+Recommends: $recommends
}Section: net
Priority: optional
Homepage: https://www.beebeep.net
Description: $description_tail
EOF
  ( cd "$root" && find usr -type f -print0 | sort -z | xargs -0 md5sum > DEBIAN/md5sums )
  find "$root" -type d -exec chmod 0755 {} +
  dpkg-deb --root-owner-group -Zxz --build "$root" "$OUT_DIR/$deb_name" > /dev/null
  log "wrote $OUT_DIR/$deb_name"
  log "  Depends: $depends"
  log "  Recommends: ${recommends:-none}"
}

if wanted deb; then
  DEB_ROOT="$WORK_DIR/deb/root"

  # **The client.** The tree in /usr/lib/beebeep, the desktop entry and the
  # icons under /usr/share. xdg-open opens a received file, and the
  # xdg-utils of Debian 12 and Ubuntu 22.04 finds a file's type only
  # through file(1).
  log "staging beebeep"
  install_components /usr/lib/beebeep "$DEB_ROOT/beebeep" app
  drop_webengine "$DEB_ROOT/beebeep/usr/lib/beebeep"
  install_components /usr "$DEB_ROOT/beebeep" desktop
  check_image_plugins "$DEB_ROOT/beebeep/usr/lib/beebeep"
  sign_plugins "$DEB_ROOT/beebeep/usr/lib/beebeep"
  mkdir -p "$DEB_ROOT/beebeep/usr/bin"
  # **Deliberately scripts, not symbolic links**: Qt's applicationDirPath()
  # is a link's own folder, /usr/bin, where neither qt.conf nor themes/ is.
  printf '#!/bin/sh\nexec /usr/lib/beebeep/beebeep "$@"\n' > "$DEB_ROOT/beebeep/usr/bin/beebeep"
  chmod 0755 "$DEB_ROOT/beebeep/usr/bin/beebeep"
  build_deb beebeep "secure peer-to-peer messenger for your network
 BeeBEEP lets people on the same network chat, share files and create
 groups with no server: every message is end-to-end encrypted and stays
 between the people who exchange it. It also works across networks through
 its peers, and talks to BeeBEEP 5.x." "xdg-utils, file"
  check_packed_plugins "$OUT_DIR/beebeep_${VERSION}-${DEB_REVISION}_amd64.deb" usr/lib/beebeep

  # **The relay, a package of its own**: a product apart, for servers and
  # administrators, that the client's package does not carry (and that
  # needs nothing of it: its tree is complete, its own Qt included, in
  # /usr/lib/beebeep-relay). Its systemd unit is installed but
  # **deliberately not enabled**: no maintainer script enables or starts
  # it -- the administrator writes the master secret first (the unit's own
  # header says how), then enables it.
  log "staging beebeep-relay"
  install_components /usr/lib/beebeep-relay "$DEB_ROOT/beebeep-relay" relay
  mkdir -p "$DEB_ROOT/beebeep-relay/usr/bin"
  printf '#!/bin/sh\nexec /usr/lib/beebeep-relay/beebeep-relay "$@"\n' > "$DEB_ROOT/beebeep-relay/usr/bin/beebeep-relay"
  chmod 0755 "$DEB_ROOT/beebeep-relay/usr/bin/beebeep-relay"
  install -D -m 0644 "$REPO_DIR/assets/linux/beebeep-relay.service" "$DEB_ROOT/beebeep-relay/usr/lib/systemd/system/beebeep-relay.service"
  build_deb beebeep-relay "headless BeeBEEP node that relays messages between peers
 beebeep-relay is the BeeBEEP node without a window, for a server: it
 joins the network like any other peer and relays end-to-end encrypted
 messages between the peers that cannot reach each other directly,
 reading none of them. It installs a systemd service, not enabled: see
 /usr/lib/systemd/system/beebeep-relay.service for the steps." ""
fi

# ------------------------------------------------------------------------------
# 4. AppImage: the client, plus the libraries a distribution may lack
# ------------------------------------------------------------------------------
# fetch <url> <sha256> <file>
fetch() {
  if [ ! -f "$3" ] || ! echo "$2  $3" | sha256sum -c --status; then
    log "downloading $(basename "$3")"
    curl -fsSL -o "$3" "$1"
    echo "$2  $3" | sha256sum -c --status || die "$(basename "$3"): SHA-256 mismatch"
  fi
}

if wanted appimage; then
  fetch "$APPIMAGETOOL_URL" "$APPIMAGETOOL_SHA256" "$TOOLS_DIR/appimagetool-x86_64.AppImage"
  fetch "$RUNTIME_URL" "$RUNTIME_SHA256" "$TOOLS_DIR/runtime-x86_64"
  fetch "$EXCLUDELIST_URL" "$EXCLUDELIST_SHA256" "$TOOLS_DIR/excludelist"
  fetch "$PATCHELF_URL" "$PATCHELF_SHA256" "$TOOLS_DIR/patchelf.tar.gz"
  chmod +x "$TOOLS_DIR/appimagetool-x86_64.AppImage"
  tar -xzf "$TOOLS_DIR/patchelf.tar.gz" -C "$TOOLS_DIR" ./bin/patchelf
  PATCHELF="$TOOLS_DIR/bin/patchelf"

  APPDIR="$WORK_DIR/appimage/BeeBEEP.AppDir"
  APP_LIB_ROOT="$APPDIR/usr/lib/beebeep"
  APPIMAGE_NAME="BeeBEEP-$VERSION-x86_64.AppImage"
  log "staging $APPIMAGE_NAME"
  install_components "$APP_LIB_ROOT" "" app
  drop_webengine "$APP_LIB_ROOT"
  install_components "$APPDIR/usr" "" desktop
  check_image_plugins "$APP_LIB_ROOT"
  sign_plugins "$APP_LIB_ROOT"
  # **Deliberately without the GTK platform theme**: it would drag GTK 3
  # into the image, whose themes and modules then mismatch the host's; the
  # portal theme (D-Bus only) gives native dialogs where a portal runs.
  rm -f "$APP_LIB_ROOT/plugins/platformthemes/libqgtk3.so"
  # A script, like the deb's /usr/bin entries: a link would make the image's
  # root Qt's applicationDirPath(), missing qt.conf and themes/.
  printf '#!/bin/sh\nexec "$(dirname "$(readlink -f "$0")")/usr/lib/beebeep/beebeep" "$@"\n' > "$APPDIR/AppRun"
  chmod 0755 "$APPDIR/AppRun"
  cp "$APPDIR/usr/share/applications/beebeep.desktop" "$APPDIR/beebeep.desktop"
  cp "$APPDIR/usr/share/icons/hicolor/scalable/apps/beebeep.svg" "$APPDIR/beebeep.svg"
  cp "$APPDIR/usr/share/icons/hicolor/512x512/apps/beebeep.png" "$APPDIR/.DirIcon"

  # Every library an ELF file of the image resolves outside it, unless the
  # AppImage excludelist says the host must provide it (glibc, libstdc++,
  # the GL stack, X11 core, fontconfig...), goes into lib/ with a RUNPATH of
  # $ORIGIN, so its own dependencies resolve there too -- never through
  # LD_LIBRARY_PATH, which would leak into the programs BeeBEEP starts
  # (xdg-open, a file manager).
  # Ours on top of the list: OpenSSL (the host's gets the security fixes,
  # and Qt's TLS backend loads the host's libssl, which must meet the
  # libcrypto it was built with), GLib and D-Bus (a bundled GLib loads the
  # host's GIO modules, built against the host's own), and the low-level
  # system libraries they pull in. Every desktop distribution has them.
  excluded="$( grep -v '^#' "$TOOLS_DIR/excludelist" | awk 'NF { print $1 }'
    printf '%s\n' libcrypto.so.3 libssl.so.3 libglib-2.0.so.0 libgobject-2.0.so.0 libgio-2.0.so.0 \
      libgmodule-2.0.so.0 libgthread-2.0.so.0 libdbus-1.so.3 libsystemd.so.0 libselinux.so.1 \
      libmount.so.1 libblkid.so.1 libcap.so.2 libffi.so.8 libpcre2-8.so.0 )"
  while true; do
    added=0
    while IFS= read -r library; do
      name="$( basename "$library" )"
      if grep -qxF "$name" <<< "$excluded" || [ -e "$APP_LIB_ROOT/lib/$name" ]; then
        continue
      fi
      cp -L "$library" "$APP_LIB_ROOT/lib/$name"
      chmod 0755 "$APP_LIB_ROOT/lib/$name"
      "$PATCHELF" --set-rpath '$ORIGIN' "$APP_LIB_ROOT/lib/$name"
      added=$(( added + 1 ))
    done < <( elf_files "$APP_LIB_ROOT" | xargs -r -n1 ldd 2> /dev/null | awk '$2 == "=>" && $3 ~ /^\// { print $3 }' | grep -v "^$APPDIR" | sort -u )
    [ "$added" -eq 0 ] && break
  done

  # The AppDir as appimagetool packs it: patchelf above left every library loadable, and nothing touched the
  # plugins since they were signed.
  drop_unused_needed "$APP_LIB_ROOT" libbrotlicommon.so.1
  check_load_alignment "$APPDIR"
  check_plugins "$APP_LIB_ROOT"
  ARCH=x86_64 APPIMAGE_EXTRACT_AND_RUN=1 "$TOOLS_DIR/appimagetool-x86_64.AppImage" \
    --runtime-file "$TOOLS_DIR/runtime-x86_64" "$APPDIR" "$OUT_DIR/$APPIMAGE_NAME" > "$WORK_DIR/appimage/appimagetool.log" 2>&1 \
    || die "appimagetool failed (see $WORK_DIR/appimage/appimagetool.log)"
  log "wrote $OUT_DIR/$APPIMAGE_NAME"
fi

ls -l "$OUT_DIR"
