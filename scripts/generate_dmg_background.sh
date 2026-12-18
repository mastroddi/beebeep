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
# Makes the picture behind the macOS disk image's window from its drawing:
#
#   assets/macos/dmg/background.svg         the drawing, edited by hand
#   assets/macos/dmg/background.tiff        640x400 and 1280x800 in one file;
#                                           Finder takes the one for its screen
#   assets/macos/dmg/background.svg.sha256  the drawing the picture was made from
#
# All three are committed: a release needs no Inkscape, and ships the picture
# that was looked at. deploy_macos.sh refuses a picture whose drawing has
# changed since.
#
# **Inkscape only**: macOS's own SVG rendering draws the gradients differently.
#
# Usage: scripts/generate_dmg_background.sh   (macOS: tiffutil is Apple's)

set -euo pipefail

SCRIPT_DIR="$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )"
DMG_ASSETS="$( dirname "$SCRIPT_DIR" )/assets/macos/dmg"

die() { echo "[generate_dmg_background] ERROR: $*" >&2; exit 1; }
command -v inkscape > /dev/null || die "inkscape is needed on PATH (brew install --cask inkscape)"
command -v tiffutil > /dev/null || die "tiffutil is needed (macOS only)"

WORK_DIR="$( mktemp -d )"
trap 'rm -f "$WORK_DIR/background.png" "$WORK_DIR/background@2x.png" "$WORK_DIR/background.tiff"; rmdir "$WORK_DIR"' EXIT

inkscape "$DMG_ASSETS/background.svg" --export-type=png --export-width=640 --export-height=400 \
  --export-filename="$WORK_DIR/background.png" > /dev/null 2>&1 || die "inkscape failed"
# 144 dpi in the file is what makes the second picture the first one's 2x.
inkscape "$DMG_ASSETS/background.svg" --export-type=png --export-width=1280 --export-height=800 \
  --export-filename="$WORK_DIR/background@2x.png" > /dev/null 2>&1 || die "inkscape failed"
sips -s dpiWidth 72 -s dpiHeight 72 "$WORK_DIR/background.png" > /dev/null
sips -s dpiWidth 144 -s dpiHeight 144 "$WORK_DIR/background@2x.png" > /dev/null
tiffutil -cathidpicheck "$WORK_DIR/background.png" "$WORK_DIR/background@2x.png" -out "$WORK_DIR/background.tiff" \
  || die "tiffutil refuses the pair"

cp "$WORK_DIR/background.tiff" "$DMG_ASSETS/background.tiff"
shasum -a 256 "$DMG_ASSETS/background.svg" | cut -d' ' -f1 > "$DMG_ASSETS/background.svg.sha256"
echo "[generate_dmg_background] wrote $DMG_ASSETS/background.tiff and background.svg.sha256"
