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

# Exit immediately if a command exits with a non-zero status
set -e

# --windows-only: the Windows .ico and nothing else, so a run on one system
# leaves every other platform's committed output as it is.
WINDOWS_ONLY=0
for arg in "$@"; do
    case "$arg" in
        --windows-only) WINDOWS_ONLY=1 ;;
        *) echo "Usage: $0 [--windows-only]"; exit 1 ;;
    esac
done

# ==============================================================================
# INSTALLATION OF DEPENDENCIES
# ==============================================================================
install_dependencies() {
    local TOOLS=("inkscape" "imagemagick" "png2icns")
    local MISSING=()

    for tool in "${TOOLS[@]}"; do
        if [ "$tool" = "imagemagick" ]; then
            if ! command -v magick &> /dev/null && ! command -v convert &> /dev/null; then
                MISSING+=("imagemagick")
            fi
        elif [ "$tool" = "png2icns" ]; then
            if [ "$WINDOWS_ONLY" -eq 0 ] && ! command -v png2icns &> /dev/null; then
                MISSING+=("libicns-utils")
            fi
        else
            if ! command -v "$tool" &> /dev/null; then
                MISSING+=("$tool")
            fi
        fi
    done

    if [ ${#MISSING[@]} -ne 0 ]; then
        echo "Missing required packages: ${MISSING[*]}"
        if [[ $EUID -ne 0 ]]; then
            echo "Please run this script with sudo to install missing dependencies:"
            echo "  sudo $0"
            exit 1
        fi
        apt update && apt install -y "${MISSING[@]}"
    fi
}

install_dependencies

# ==============================================================================
# SCRIPT LOGIC
# ==============================================================================
#
# Platform app icons from the logo (section 1 says which rendering where). Inkscape
# rasterizes the SVGs (ImageMagick's own SVG reader drops clip paths and
# masks); ImageMagick composites and builds the .ico; png2icns builds the
# .icns.

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"

ICONS_DIR="$PROJECT_ROOT/assets/icons"
GENERATED_DIR="$ICONS_DIR/generated"
ANDROID_RES="$PROJECT_ROOT/assets/android/res"
FLAT_SVG="$ICONS_DIR/beebeep-flat.svg"
# The rich bee for a light or any ground: Windows' large icons.
RICH_SVG="$ICONS_DIR/beebeep.svg"
MONO_SVG="$ICONS_DIR/beebeep-mono.svg"
# The rich bee for a dark ground: the splash's, drawn again by the iOS launch screen.
DARK_SVG="$ICONS_DIR/beebeep-dark.svg"
# Opaque ground where the platform requires one (iOS, Android): the night blue
# of the splash and of the iOS launch screen, under the dark-ground bee.
TILE_COLOR="#092436"
WORK_DIR="$(mktemp -d)"

cleanup() {
    rm -rf "$WORK_DIR"
}
trap cleanup EXIT

for svg in "$FLAT_SVG" "$RICH_SVG" "$MONO_SVG" "$DARK_SVG"; do
    if [ ! -f "$svg" ]; then echo "Error: $svg not found"; exit 1; fi
done

if command -v magick &> /dev/null; then MAGICK_CMD="magick"; else MAGICK_CMD="convert"; fi

# render <svg> <size> <out.png>
render() {
    inkscape "$1" --export-type=png --export-filename="$3" -w "$2" -h "$2" > /dev/null 2>&1
}

# tile <svg> <size> <artwork percent> <square|circle> <out.png> -- the logo on an opaque TILE_COLOR ground
tile() {
    local size=$2
    local art=$(( size * $3 / 100 ))
    render "$1" "$art" "$WORK_DIR/art.png"
    if [ "$4" = "circle" ]; then
        $MAGICK_CMD -size "${size}x${size}" xc:none -fill "$TILE_COLOR" \
            -draw "circle $(( size / 2 )),$(( size / 2 )) $(( size / 2 )),0" \
            "$WORK_DIR/art.png" -gravity center -composite "$5"
    else
        $MAGICK_CMD -size "${size}x${size}" "xc:$TILE_COLOR" \
            "$WORK_DIR/art.png" -gravity center -composite -alpha off "$5"
    fi
}

# rounded <svg> <size> <out.png> -- macOS's own shape: a TILE_COLOR rounded square of 824/1024 of the canvas
# (Apple's icon grid: 100/1024 transparent all round, corners of 185/1024), the logo at 80% of the square
rounded() {
    local size=$2
    local inset=$(( size * 100 / 1024 ))
    local radius=$(( size * 185 / 1024 ))
    local square=$(( size - 2 * inset ))
    local art=$(( square * 80 / 100 ))
    render "$1" "$art" "$WORK_DIR/art.png"
    $MAGICK_CMD -size "${size}x${size}" xc:none -fill "$TILE_COLOR" \
        -draw "roundrectangle $inset,$inset $(( size - inset - 1 )),$(( size - inset - 1 )) $radius,$radius" \
        "$WORK_DIR/art.png" -gravity center -composite -depth 8 "PNG32:$3" # 8-bit RGBA: png2icns skips a 16-bit image
}

# padded <svg> <size> <artwork percent> <out.png> -- the logo centered on a transparent canvas
padded() {
    local art=$(( $2 * $3 / 100 ))
    render "$1" "$art" "$WORK_DIR/art.png"
    $MAGICK_CMD -size "${2}x${2}" xc:none "$WORK_DIR/art.png" -gravity center -composite "$4"
}

echo "Generating app icons for all platforms..."

# 1. Windows .ico -- every size the shell asks for, transparent. The flat bee
#    up to 32 px (lists and small views), where the
#    rich bee's gloss turns to mush; the rich logo from 48 px (the desktop,
#    the Start menu's large icons, Explorer's large views).
mkdir -p "$GENERATED_DIR/windows"
ICO_PNGS=()
for size in 16 24 32 48 64 128 256; do
    if [ "$size" -le 32 ]; then ico_svg="$FLAT_SVG"; else ico_svg="$RICH_SVG"; fi
    render "$ico_svg" "$size" "$WORK_DIR/ico_$size.png"
    ICO_PNGS+=("$WORK_DIR/ico_$size.png")
done
$MAGICK_CMD "${ICO_PNGS[@]}" "$GENERATED_DIR/windows/beebeep.ico"
if [ "$WINDOWS_ONLY" -eq 1 ]; then
    echo "Done: $GENERATED_DIR/windows/beebeep.ico (--windows-only)"
    exit 0
fi

# 2. macOS .icns -- the iOS icon's ground and bee in macOS's own rounded square: an
#    icon without that shape is put by macOS 26 in a grey frame of the system's.
mkdir -p "$GENERATED_DIR/macos"
if command -v iconutil &> /dev/null; then
    # On a Mac, Apple's own tool: png2icns stores 256 px and up as JPEG 2000, which macOS 26 does not read.
    mkdir -p "$WORK_DIR/beebeep.iconset"
    for size in 16 32 128 256 512; do
        rounded "$DARK_SVG" "$size" "$WORK_DIR/beebeep.iconset/icon_${size}x${size}.png"
        rounded "$DARK_SVG" "$(( size * 2 ))" "$WORK_DIR/beebeep.iconset/icon_${size}x${size}@2x.png"
    done
    iconutil -c icns "$WORK_DIR/beebeep.iconset" -o "$GENERATED_DIR/macos/beebeep.icns"
    # macOS 26's Dock looks -- light, dark, tinted -- come from an Icon Composer document: actool drops the dark
    # and tinted images of a Mac appiconset. Only Assets.car is kept: the .icns it also writes has one look.
    mkdir -p "$WORK_DIR/actool"
    xcrun actool "$GENERATED_DIR/macos/BeeBEEP.icon" --compile "$WORK_DIR/actool" --platform macosx \
        --minimum-deployment-target 14.4 --app-icon BeeBEEP --output-partial-info-plist "$WORK_DIR/actool/partial.plist" > /dev/null
    cp "$WORK_DIR/actool/Assets.car" "$GENERATED_DIR/macos/Assets.car"
else
    mkdir -p "$WORK_DIR/iconset"
    for size in 16 32 48 128 256 512 1024; do
        rounded "$DARK_SVG" "$size" "$WORK_DIR/iconset/icon_${size}.png"
    done
    png2icns "$GENERATED_DIR/macos/beebeep.icns" "$WORK_DIR"/iconset/*.png > /dev/null
fi

# 3. iOS -- the asset catalog CMakeLists.txt adds to the app: the AppIcon
#    and the launch screen Info.plist's UILaunchScreen names.
#    The AppIcon: opaque (the App Store rejects transparency), one 1024 px
#    image Xcode scales to every slot; the system rounds the corners. The
#    splash's bee on the launch screen's night blue: a tap on the icon opens
#    on the same colour.
#    The launch screen: LaunchBackground, the night blue of BeeBEEP's splash
#    where its bee sits, and LaunchBee, the splash's bee (the rich, dark-ground
#    file) as large as the splash draws it on a 393 x 852 pt iPhone (151 pt)
#    and 89 pt above the centre where the splash puts it: iOS centres the
#    image, so it is the bee over a transparent band 2 x 89 pt high.
IOS_CATALOG="$GENERATED_DIR/ios/Assets.xcassets"
mkdir -p "$IOS_CATALOG/AppIcon.appiconset" "$IOS_CATALOG/LaunchBee.imageset" "$IOS_CATALOG/LaunchBackground.colorset"
cat <<JSON > "$IOS_CATALOG/Contents.json"
{
  "info": {"version": 1, "author": "xcode"}
}
JSON
#    With the Home Screen's dark and tinted looks (iOS 18: the icon follows the
#    theme, as other apps): the dark one is the bee alone, on the transparency iOS fills with its own
#    dark ground; the tinted one the same bee in greys, which iOS colours with the tint chosen.
tile "$DARK_SVG" 1024 80 square "$IOS_CATALOG/AppIcon.appiconset/icon_1024.png"
padded "$DARK_SVG" 1024 80 "$IOS_CATALOG/AppIcon.appiconset/icon_1024_dark.png"
$MAGICK_CMD "$IOS_CATALOG/AppIcon.appiconset/icon_1024_dark.png" -colorspace Gray -depth 8 \
    "PNG32:$IOS_CATALOG/AppIcon.appiconset/icon_1024_tinted.png"
cat <<JSON > "$IOS_CATALOG/AppIcon.appiconset/Contents.json"
{
  "images": [
    {"idiom": "universal", "platform": "ios", "size": "1024x1024", "filename": "icon_1024.png"},
    {"appearances": [{"appearance": "luminosity", "value": "dark"}],
     "idiom": "universal", "platform": "ios", "size": "1024x1024", "filename": "icon_1024_dark.png"},
    {"appearances": [{"appearance": "luminosity", "value": "tinted"}],
     "idiom": "universal", "platform": "ios", "size": "1024x1024", "filename": "icon_1024_tinted.png"}
  ],
  "info": {"version": 1, "author": "xcode"}
}
JSON
# launch_bee <scale> -- the bee in a 151 pt square at the top of a 151 x (151 + 2 x 89) pt transparent canvas
launch_bee() {
    local box=$(( 151 * $1 )) lift=$(( 89 * $1 ))
    render "$DARK_SVG" "$box" "$WORK_DIR/bee.png"
    $MAGICK_CMD -size "${box}x$(( box + 2 * lift ))" xc:none "$WORK_DIR/bee.png" -gravity north -composite \
        "$IOS_CATALOG/LaunchBee.imageset/launch_bee@$1x.png"
}
launch_bee 2
launch_bee 3
cat <<JSON > "$IOS_CATALOG/LaunchBee.imageset/Contents.json"
{
  "images": [
    {"idiom": "universal", "scale": "2x", "filename": "launch_bee@2x.png"},
    {"idiom": "universal", "scale": "3x", "filename": "launch_bee@3x.png"}
  ],
  "info": {"version": 1, "author": "xcode"}
}
JSON
cat <<JSON > "$IOS_CATALOG/LaunchBackground.colorset/Contents.json"
{
  "colors": [
    {"idiom": "universal", "color": {"color-space": "srgb", "components": {"red": "0x09", "green": "0x24", "blue": "0x36", "alpha": "1.000"}}}
  ],
  "info": {"version": 1, "author": "xcode"}
}
JSON

# 4. Android -- an adaptive icon (API 26+, every device Qt 6 supports):
#    TILE_COLOR background, the dark-ground logo as foreground and the one-tint
#    logo as the themed-icon layer (Android 13+). Both layers are 108dp,
#    the artwork inside the 66dp safe zone every launcher mask keeps.
#    ic_launcher.png stays as the round fallback for launchers that ignore
#    adaptive icons.
mkdir -p "$ANDROID_RES/mipmap-anydpi-v26" "$ANDROID_RES/values"
for pair in mdpi:2 hdpi:3 xhdpi:4 xxhdpi:6 xxxhdpi:8; do
    density=${pair%%:*}
    half_scale=${pair##*:}
    layer=$(( 54 * half_scale ))
    legacy=$(( 24 * half_scale ))
    mkdir -p "$ANDROID_RES/mipmap-$density"
    padded "$DARK_SVG" "$layer" 60 "$ANDROID_RES/mipmap-$density/ic_launcher_foreground.png"
    padded "$MONO_SVG" "$layer" 60 "$ANDROID_RES/mipmap-$density/ic_launcher_monochrome.png"
    tile "$DARK_SVG" "$legacy" 72 circle "$ANDROID_RES/mipmap-$density/ic_launcher.png"
done

cat <<XML > "$ANDROID_RES/mipmap-anydpi-v26/ic_launcher.xml"
<?xml version="1.0" encoding="utf-8"?>
<!-- Generated by scripts/generate_asset_app_icon.sh. -->
<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">
    <background android:drawable="@color/ic_launcher_background"/>
    <foreground android:drawable="@mipmap/ic_launcher_foreground"/>
    <monochrome android:drawable="@mipmap/ic_launcher_monochrome"/>
</adaptive-icon>
XML

cat <<XML > "$ANDROID_RES/values/ic_launcher_background.xml"
<?xml version="1.0" encoding="utf-8"?>
<!-- Generated by scripts/generate_asset_app_icon.sh. -->
<resources>
    <color name="ic_launcher_background">$TILE_COLOR</color>
</resources>
XML

# 5. Linux -- hicolor scalable SVG plus a 512 px PNG for tools that want a bitmap.
mkdir -p "$GENERATED_DIR/linux/hicolor/scalable/apps" "$GENERATED_DIR/linux/hicolor/512x512/apps"
cp "$FLAT_SVG" "$GENERATED_DIR/linux/hicolor/scalable/apps/beebeep.svg"
render "$FLAT_SVG" 512 "$GENERATED_DIR/linux/hicolor/512x512/apps/beebeep.png"

# ==============================================================================
# SUMMARY REPORT
# ==============================================================================
echo ""
echo "=========================================================="
echo " GENERATION COMPLETED SUCCESSFULLY"
echo "=========================================================="
echo "Assets generated and deployed:"
echo ""
echo "- Windows: $GENERATED_DIR/windows/beebeep.ico"
echo "- macOS:   $GENERATED_DIR/macos/beebeep.icns"
echo "- iOS:     $GENERATED_DIR/ios/Assets.xcassets/ (AppIcon, LaunchBee, LaunchBackground)"
echo "- Android: $ANDROID_RES/mipmap-*/ic_launcher*.png, mipmap-anydpi-v26/ic_launcher.xml"
echo "- Linux:   $GENERATED_DIR/linux/hicolor/{scalable,512x512}/apps/"
echo "=========================================================="
