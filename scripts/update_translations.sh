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
# Refreshes translations/*.ts from every qsTr()/tr() string under src/, then
# prints how many strings each file still has to translate (and which ones).
# The .qm files are not generated here: building beebeep on any desktop
# whose Qt has LinguistTools runs lrelease on the same .ts files (root
# CMakeLists.txt).
#
# Usage: scripts/update_translations.sh [--build-dir <dir>]   (from any directory)
#
# BeeBEEP's own plugins (call, screenshare) have no translation file of
# their own: their strings are BeeBEEP's, in beebeep_*.ts -- one file per
# language for everything that ships with BeeBEEP. A plugin under
# src/plugins/<x>/ with a translations/<x>_*.ts of its own (the SDK's sample,
# as a third party's plugin would) is refreshed from its own sources apart,
# and its strings never enter beebeep_*.ts.
#
# lupdate must be Qt 6's: Qt 5's (the distro's /usr/bin/lupdate, typically)
# misreads Qt 6 QML and rewrites the whole .ts differently. Picked in order:
#   1. $LUPDATE, if set
#   2. <Qt prefix>/bin/lupdate of the CMake build --build-dir names (or
#      $BEEBEEP_BUILD_DIR), read from its CMakeCache.txt: its Qt6_DIR, or
#      QT_HOST_PATH for a cross build such as Android -- for a build folder
#      that is not under build/
#   3. the same from a CMake build under build/, then under ../build/ -- a
#      checkout that builds this tree as a subdirectory keeps its build
#      folders beside it, not inside it
#   4. lupdate on PATH
# and refused unless it reports version 6 or later.

set -euo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

BUILD_DIR="${BEEBEEP_BUILD_DIR:-}"
while [ "$#" -gt 0 ]; do
  case "$1" in
    --build-dir)
      [ "$#" -ge 2 ] || { echo "Error: --build-dir needs a directory" >&2; exit 1; }
      BUILD_DIR="$2"
      shift 2
      ;;
    --build-dir=*)
      BUILD_DIR="${1#--build-dir=}"
      shift
      ;;
    *)
      echo "Usage: $0 [--build-dir <dir>]" >&2
      exit 1
      ;;
  esac
done

# A relative build directory is the caller's, from the folder it ran in:
# made absolute before the script moves to the project root.
case "$BUILD_DIR" in
  ""|/*) ;;
  *) BUILD_DIR="$PWD/$BUILD_DIR" ;;
esac
cd "$PROJECT_ROOT"

# The language list lives in root CMakeLists.txt's
# set(BEEBEEP_TRANSLATION_CODES ...) block; beebeep_xx.ts, the template for a
# new language, is refreshed too (it never compiles, so CMake leaves it out).
# Read loops here and below, not mapfile: macOS still ships bash 3.2, which has none.
CODES=()
while IFS= read -r code; do
  CODES+=("$code")
done < <(awk '/set\(BEEBEEP_TRANSLATION_CODES/,/\)/' CMakeLists.txt \
  | sed -e 's/set(BEEBEEP_TRANSLATION_CODES//' -e 's/)//' | tr -s ' \t' '\n' | grep -v '^$')

if [ "${#CODES[@]}" -eq 0 ]; then
  echo "Error: no language codes found in CMakeLists.txt's BEEBEEP_TRANSLATION_CODES block" >&2
  exit 1
fi

TS_FILES=()
for code in "${CODES[@]}"; do
  TS_FILES+=("translations/beebeep_${code}.ts")
done
TS_FILES+=("translations/beebeep_xx.ts")

for ts_file in "${TS_FILES[@]}"; do
  if [ ! -f "$ts_file" ]; then
    echo "Error: $ts_file is missing -- create it from translations/beebeep_xx.ts" >&2
    exit 1
  fi
done

# The Qt prefix a CMakeCache.txt was configured with, empty when none.
qt_prefix_of_cache()
{
  local cache="$1" prefix
  [ -f "$cache" ] || return 0
  prefix="$(grep -m1 '^QT_HOST_PATH:' "$cache" | cut -d= -f2- || true)"
  if [ -z "$prefix" ]; then
    prefix="$(grep -m1 '^Qt6_DIR:' "$cache" | cut -d= -f2- | sed 's|/lib/cmake/Qt6$||' || true)"
  fi
  echo "$prefix"
}

find_lupdate()
{
  if [ -n "${LUPDATE:-}" ]; then
    echo "$LUPDATE"
    return
  fi

  local cache prefix
  if [ -n "$BUILD_DIR" ]; then
    prefix="$(qt_prefix_of_cache "$BUILD_DIR/CMakeCache.txt")"
    if [ -n "$prefix" ] && [ -x "$prefix/bin/lupdate" ]; then
      echo "$prefix/bin/lupdate"
      return
    fi
    echo "Error: $BUILD_DIR has no CMakeCache.txt with a Qt whose bin/lupdate exists" >&2
    exit 1
  fi
  for cache in build/*/CMakeCache.txt ../build/*/CMakeCache.txt; do
    [ -f "$cache" ] || continue
    prefix="$(qt_prefix_of_cache "$cache")"
    if [ -n "$prefix" ] && [ -x "$prefix/bin/lupdate" ]; then
      echo "$prefix/bin/lupdate"
      return
    fi
  done

  command -v lupdate || true
}

LUPDATE_BIN="$(find_lupdate)"
if [ -z "$LUPDATE_BIN" ]; then
  echo "Error: lupdate not found -- pass --build-dir <a configured build> or set LUPDATE=/path/to/Qt/6.x/<platform>/bin/lupdate" >&2
  exit 1
fi

LUPDATE_VERSION="$("$LUPDATE_BIN" -version 2>&1 | grep -o '[0-9]\+\.[0-9]\+\.[0-9]\+' | head -1)"
if [ -z "$LUPDATE_VERSION" ] || [ "${LUPDATE_VERSION%%.*}" -lt 6 ]; then
  echo "Error: $LUPDATE_BIN is lupdate ${LUPDATE_VERSION:-of unknown version}; Qt 6 is required" >&2
  echo "       set LUPDATE=/path/to/Qt/6.x/<platform>/bin/lupdate" >&2
  exit 1
fi

echo "--------------------------------------------------------"
echo "lupdate: $LUPDATE_BIN ($LUPDATE_VERSION)"
echo "Files:"
printf '  - %s\n' "${TS_FILES[@]}"
echo "--------------------------------------------------------"

# BeeBEEP's own strings: every folder of src/ but plugins/, and every plugin
# with no translation file of its own -- BeeBEEP's own plugins.
BEEBEEP_SOURCE_DIRS=()
while IFS= read -r source_dir; do
  BEEBEEP_SOURCE_DIRS+=("$source_dir")
done < <(find src -mindepth 1 -maxdepth 1 -type d ! -name plugins | sort)
for plugin_dir in src/plugins/*/; do
  plugin_dir="${plugin_dir%/}"
  plugin_id="$(basename "$plugin_dir")"
  ls "$plugin_dir"/translations/"${plugin_id}"_*.ts > /dev/null 2>&1 || BEEBEEP_SOURCE_DIRS+=("$plugin_dir")
done
"$LUPDATE_BIN" "${BEEBEEP_SOURCE_DIRS[@]}" -recursive -no-obsolete -ts "${TS_FILES[@]}"

# A plugin with files of its own: its strings, from its own tree into its own translations/<id>_*.ts.
for plugin_dir in src/plugins/*/; do
  plugin_dir="${plugin_dir%/}"
  plugin_id="$(basename "$plugin_dir")"
  PLUGIN_TS=()
  while IFS= read -r plugin_ts; do
    PLUGIN_TS+=("$plugin_ts")
  done < <(ls "$plugin_dir"/translations/"${plugin_id}"_*.ts 2>/dev/null || true)
  [ "${#PLUGIN_TS[@]}" -gt 0 ] || continue
  echo "Plugin $plugin_id:"
  printf '  - %s\n' "${PLUGIN_TS[@]}"
  "$LUPDATE_BIN" "$plugin_dir" -recursive -no-obsolete -ts "${PLUGIN_TS[@]}"
  TS_FILES+=("${PLUGIN_TS[@]}")
done

echo ""
echo "========================================================"
echo "TRANSLATION STATUS"
echo "========================================================"

for ts_file in "${TS_FILES[@]}"; do
  total="$(grep -c '<message' "$ts_file" || true)"
  unfinished="$(grep -c 'type="unfinished"' "$ts_file" || true)"
  language="$(grep -o -m1 'language="[^"]*"' "$ts_file" | cut -d'"' -f2 || true)"

  echo "File: $ts_file (language: ${language:-unset})"
  echo "  - Total strings: $total"

  # English is the source language: an untranslated entry simply shows its
  # source text, so counting or listing them as missing would only be noise.
  if [ "$language" = "en" ]; then
    echo "  - Source language, nothing to translate"
    echo "--------------------------------------------------------"
    continue
  fi
  if [ -z "$language" ]; then
    echo "  - Template for a new language, nothing to translate"
    echo "--------------------------------------------------------"
    continue
  fi

  echo "  - Translated:    $(( total - unfinished ))"
  echo "  - Missing:       $unfinished"

  # A file nobody started yet would only list every string: its count says it all.
  if [ "$unfinished" -gt 0 ] && [ "$unfinished" -lt "$total" ]; then
    echo "  Untranslated (context: source):"
    awk '
      /<name>/        { gsub(/.*<name>|<\/name>.*/, ""); context = $0 }
      /<source>/      { source = $0; gsub(/.*<source>|<\/source>.*/, "", source) }
      /type="unfinished"/ { print "    " context ": " source }
    ' "$ts_file"
  fi
  echo "--------------------------------------------------------"
done
