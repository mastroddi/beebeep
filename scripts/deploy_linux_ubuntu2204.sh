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
# Builds the Linux packages of scripts/deploy_linux.sh on Ubuntu 22.04
# with its GCC 12: the release recipe. A binary asks for the glibc and
# libstdc++ of the system it was built on, so the packages built here run
# on Ubuntu 22.04, Debian 12 and everything newer -- Qt 6.12's own
# libraries ask for no more (glibc 2.34, GLIBCXX_3.4.29).
#
# Usage:
#   scripts/deploy_linux_ubuntu2204.sh --qt ~/Qt/6.12.1/gcc_64
#                                      [--rootfs DIR] [--only tar|deb|appimage]
#                                      [--signing-key FILE]
#                                      [--maintainer "Name <email>"] [--allow-dirty]
#   scripts/deploy_linux_ubuntu2204.sh --inside --qt DIR [--only ...]
#   either form with --unsigned-plugins: CI's build proof, NEVER for
#   distribution (deploy_linux.sh says why); --allow-dirty likewise goes
#   through to deploy_linux.sh, which refuses uncommitted changes without it
#
# Without --inside, on any Linux host: prepares an Ubuntu 22.04 root
# filesystem once in DIR (default build/rootfs-ubuntu-22.04: the official
# Ubuntu Base image, pinned by version and SHA-256, plus the build
# packages), enters it as an unprivileged user namespace (`unshare` and
# `chroot`: no root, no Docker; needs a subordinate uid range in
# /etc/subuid, as any rootless container does) with this tree and the Qt
# folder mounted at their own paths, and runs itself there with --inside.
# **The plugin signing key** (--signing-key, default
# ~/.config/beebeep/plugin-signing-key.pem): deploy_linux.sh signs the call
# plugin inside, so the key is bind-mounted read-only on a tmpfs of the
# namespace, at /run/beebeep-signing-key/key.pem -- never copied into the
# rootfs, the build folder or the tree, and gone when the namespace ends.
# The rootfs is kept for the next run; remove it with
# `unshare --map-root-user --map-auto rm -rf DIR`.
#
# With --inside, as root on an Ubuntu 22.04 system (the rootfs above, or
# a CI container): installs the build packages, fetches CMake (Qt 6.12
# needs 3.25, Ubuntu 22.04 has 3.22), and runs deploy_linux.sh with
# GCC 12 into build/deploy-linux-release-ubuntu2204, the packages into
# build/deploy-linux-packages.
#
# **The packager** (--maintainer, default $BEEBEEP_PACKAGE_MAINTAINER):
# whoever builds names themselves, "Name <email>", in each package's
# Maintainer field; the script stops without one, before any download. The
# chroot clears the environment, so the name is passed on into it.

set -euo pipefail
umask 022

SCRIPT_DIR="$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )"
REPO_DIR="$( dirname "$SCRIPT_DIR" )"

QT_DIR="${BEEBEEP_QT_DIR:-}"
ROOTFS_DIR="$REPO_DIR/build/rootfs-ubuntu-22.04"
BUILD_DIR="$REPO_DIR/build/deploy-linux-release-ubuntu2204"
OUT_DIR="$REPO_DIR/build/deploy-linux-packages"
INSIDE=0
ONLY_ARGS=()
SIGNING_KEY="${BEEBEEP_PLUGIN_SIGNING_KEY:-$HOME/.config/beebeep/plugin-signing-key.pem}"
UNSIGNED_ARGS=()
DIRTY_ARGS=()
MAINTAINER="${BEEBEEP_PACKAGE_MAINTAINER:-}"

# Pinned.
UBUNTU_BASE_URL="https://cdimage.ubuntu.com/ubuntu-base/releases/22.04/release/ubuntu-base-22.04.5-base-amd64.tar.gz"
UBUNTU_BASE_SHA256="242cd8898b33ea806ef5f13b1076ed7c76f9f989d18384452f7166692438ff1a"
CMAKE_VERSION="3.31.6"
CMAKE_URL="https://github.com/Kitware/CMake/releases/download/v$CMAKE_VERSION/cmake-$CMAKE_VERSION-linux-x86_64.tar.gz"
CMAKE_SHA256="5a1133ff103c71eb5120e2cc3de922733e7d8a26a98ae716397e8676adb367bf"
# webrtc-audio-processing needs meson 0.63; Ubuntu 22.04 has 0.61.
MESON_VERSION="1.5.2"

# What the build needs from Ubuntu 22.04: the compiler and tools
# deploy_linux.sh uses, the development files Qt 6.12's CMake packages and
# qtkeychain look for, and the runtime libraries of every file the
# packages carry -- dpkg-shlibdeps maps each one to its package, and the
# AppImage copies the ones a distribution may lack from here. libva2 and
# libva-drm2 are linked by Qt Multimedia: without them beebeep itself does
# not link.
BUILD_PACKAGES=(
  gcc-12 g++-12 ninja-build git ca-certificates curl xz-utils file dpkg-dev binutils pkg-config python3-venv openssl
  libgl-dev libegl-dev libopengl-dev libglx-dev libxkbcommon-dev libfontconfig-dev libfreetype-dev
  libssl-dev libsecret-1-dev libglib2.0-dev libdbus-1-dev
  libx11-xcb1 libxcb-cursor0 libxcb-glx0 libxcb-icccm4 libxcb-image0 libxcb-keysyms1 libxcb-randr0
  libxcb-render-util0 libxcb-shape0 libxcb-shm0 libxcb-sync1 libxcb-util1 libxcb-xfixes0 libxcb-xkb1
  libxkbcommon-x11-0 libxrandr2 libwayland-client0 libwayland-cursor0 libwayland-egl1
  libpulse0 libgssapi-krb5-2 libbrotli1 libdrm2 libzstd1 libgtk-3-0
  libva2 libva-drm2
)

while [ $# -gt 0 ]; do
  case "$1" in
    --qt) QT_DIR="$2"; shift 2 ;;
    --rootfs) ROOTFS_DIR="$2"; shift 2 ;;
    --inside) INSIDE=1; shift ;;
    --only) ONLY_ARGS=( --only "$2" ); shift 2 ;;
    --signing-key) SIGNING_KEY="$2"; shift 2 ;;
    --unsigned-plugins) UNSIGNED_ARGS=( --unsigned-plugins ); shift ;;
    --allow-dirty) DIRTY_ARGS=( --allow-dirty ); shift ;;
    --maintainer) MAINTAINER="$2"; shift 2 ;;
    -h|--help) sed -n '26,66p' "$0"; exit 0 ;;
    *) echo "Unknown option: $1" >&2; exit 2 ;;
  esac
done

log() { echo "[deploy_linux_ubuntu2204] $*"; }
die() { echo "[deploy_linux_ubuntu2204] ERROR: $*" >&2; exit 1; }

[ -n "$QT_DIR" ] && [ -f "$QT_DIR/lib/cmake/Qt6/Qt6Config.cmake" ] || die "--qt must point at a Qt 6.12 gcc_64 folder"
QT_DIR="$( cd "$QT_DIR" && pwd )"
[ -n "$MAINTAINER" ] || die "name the packager: --maintainer \"Name <email>\" or BEEBEEP_PACKAGE_MAINTAINER"

# fetch <url> <sha256> <file>
fetch() {
  if [ ! -f "$3" ] || ! echo "$2  $3" | sha256sum -c --status; then
    log "downloading $(basename "$3")"
    curl -fsSL -o "$3" "$1"
    echo "$2  $3" | sha256sum -c --status || die "$(basename "$3"): SHA-256 mismatch"
  fi
}

# ------------------------------------------------------------------------------
# Inside Ubuntu 22.04: the packages, CMake, then deploy_linux.sh with GCC 12
# ------------------------------------------------------------------------------
if [ "$INSIDE" -eq 1 ]; then
  grep -qx 'VERSION_ID="22.04"' /etc/os-release || die "--inside runs on Ubuntu 22.04 only"
  [ "$(id -u)" -eq 0 ] || die "--inside installs packages: run it as root"
  log "installing the build packages"
  export DEBIAN_FRONTEND=noninteractive
  apt-get update -qq
  apt-get install -y -qq --no-install-recommends "${BUILD_PACKAGES[@]}" > /dev/null

  TOOLS_DIR="$BUILD_DIR/tools"
  mkdir -p "$TOOLS_DIR"
  fetch "$CMAKE_URL" "$CMAKE_SHA256" "$TOOLS_DIR/cmake-$CMAKE_VERSION.tar.gz"
  if [ ! -x "$TOOLS_DIR/cmake-$CMAKE_VERSION-linux-x86_64/bin/cmake" ]; then
    tar -xzf "$TOOLS_DIR/cmake-$CMAKE_VERSION.tar.gz" -C "$TOOLS_DIR"
  fi

  # deploy_linux.sh starts a fresh configure only on an empty cache: a cache
  # left by another compiler would keep it.
  if [ -f "$BUILD_DIR/CMakeCache.txt" ] && ! grep -q '^CMAKE_CXX_COMPILER:.*g++-12$' "$BUILD_DIR/CMakeCache.txt"; then
    rm -f "$BUILD_DIR/CMakeCache.txt"
  fi
  if [ "${#UNSIGNED_ARGS[@]}" -eq 0 ] && [ ! -f "${BEEBEEP_PLUGIN_SIGNING_KEY:-/nonexistent}" ]; then
    die "the plugins cannot be signed: no key at ${BEEBEEP_PLUGIN_SIGNING_KEY:-<unset>} (BEEBEEP_PLUGIN_SIGNING_KEY; CI's proof passes --unsigned-plugins)"
  fi
  log "gcc $(gcc-12 -dumpfullversion), glibc $(ldd --version | head -1 | awk '{ print $NF }'), cmake $CMAKE_VERSION"
  export CC=gcc-12 CXX=g++-12
  export PATH="$TOOLS_DIR/cmake-$CMAKE_VERSION-linux-x86_64/bin:$PATH"
  # The static audio libraries (scripts/build_audio_libs.sh), built here
  # with GCC 12 like everything else, once per build folder; meson from
  # PyPI in a virtual environment of the tools folder.
  if [ ! -x "$TOOLS_DIR/meson-$MESON_VERSION/bin/meson" ]; then
    python3 -m venv "$TOOLS_DIR/meson-$MESON_VERSION"
    "$TOOLS_DIR/meson-$MESON_VERSION/bin/pip" install -q "meson==$MESON_VERSION"
  fi
  export PATH="$TOOLS_DIR/meson-$MESON_VERSION/bin:$PATH"
  # Built again whenever the script changed (its versions, its options)
  # or a previous run did not finish: the stamp is the script's hash,
  # written only after a whole build.
  AUDIO_LIBS_ROOT="$BUILD_DIR/audio-libs"
  AUDIO_LIBS_STAMP="$AUDIO_LIBS_ROOT/audio-libs-linux-x86_64/.built-by-$( sha256sum "$SCRIPT_DIR/build_audio_libs.sh" | cut -c1-16 )"
  if [ ! -f "$AUDIO_LIBS_STAMP" ]; then
    log "building the audio libraries"
    "$SCRIPT_DIR/build_audio_libs.sh" "$AUDIO_LIBS_ROOT"
    touch "$AUDIO_LIBS_STAMP"
  fi
  export BEEBEEP_AUDIO_LIBS_DIR="$AUDIO_LIBS_ROOT/audio-libs-linux-x86_64"
  # The tree belongs to the user who runs the outer script, mapped to
  # another uid here; git's safe.directory check would refuse it.
  export GIT_CONFIG_COUNT=1 GIT_CONFIG_KEY_0=safe.directory GIT_CONFIG_VALUE_0='*'
  exec "$SCRIPT_DIR/deploy_linux.sh" --qt "$QT_DIR" --build-dir "$BUILD_DIR" --out "$OUT_DIR" --maintainer "$MAINTAINER" "${ONLY_ARGS[@]}" "${UNSIGNED_ARGS[@]}" "${DIRTY_ARGS[@]}"
fi

# ------------------------------------------------------------------------------
# On the host: the rootfs once, then this script inside it
# ------------------------------------------------------------------------------
command -v unshare > /dev/null || die "unshare (util-linux) is needed"
KEY_TO_MOUNT=""
if [ "${#UNSIGNED_ARGS[@]}" -eq 0 ]; then
  [ -f "$SIGNING_KEY" ] || die "the plugins cannot be signed: no key at $SIGNING_KEY (--signing-key names another)"
  KEY_TO_MOUNT="$( cd "$( dirname "$SIGNING_KEY" )" && pwd )/$( basename "$SIGNING_KEY" )"
fi
grep -q "^$(id -un):" /etc/subuid || die "no subordinate uid range for $(id -un) in /etc/subuid"
ROOTFS_DIR="$( mkdir -p "$ROOTFS_DIR" && cd "$ROOTFS_DIR" && pwd )"
CACHE_DIR="$( dirname "$ROOTFS_DIR" )"
BASE_TARBALL="$CACHE_DIR/$( basename "$UBUNTU_BASE_URL" )"

if [ ! -f "$ROOTFS_DIR/.beebeep-rootfs-ready" ]; then
  fetch "$UBUNTU_BASE_URL" "$UBUNTU_BASE_SHA256" "$BASE_TARBALL"
  log "unpacking $(basename "$BASE_TARBALL") into $ROOTFS_DIR"
  # As root of a user namespace, so the image's own owners (root, _apt...)
  # land on the subordinate uids and apt can switch between them.
  unshare --map-root-user --map-auto -- tar -xzf "$BASE_TARBALL" -C "$ROOTFS_DIR" --exclude='./dev/*'
  touch "$ROOTFS_DIR/.beebeep-rootfs-ready"
fi

# **The git holding the tree, read-only**: when this tree is a subfolder of
# a larger checkout, the git that tracks it is outside REPO_DIR, and the
# build would stamp build number 0 and an unknown commit. Its top folder
# (and, for a git worktree, the repository it belongs to) is mounted
# read-only at its own path, the tree itself writable on top of it.
GIT_TOP=""
GIT_COMMON=""
if command -v git > /dev/null && git -C "$REPO_DIR" ls-files --error-unmatch -- CMakeLists.txt > /dev/null 2>&1; then
  GIT_TOP="$( git -C "$REPO_DIR" rev-parse --show-toplevel )"
  GIT_COMMON="$( cd "$REPO_DIR" && cd "$( git rev-parse --git-common-dir )" && pwd )"
  [ "$GIT_TOP" = "$REPO_DIR" ] && GIT_TOP=""
  case "$GIT_COMMON" in "$GIT_TOP"/*|"$REPO_DIR"/*) GIT_COMMON="" ;; esac
fi

log "entering $ROOTFS_DIR"
exec unshare --map-root-user --map-auto --mount --pid --fork --propagation private -- bash -c '
set -e
R="$1"; REPO="$2"; QT="$3"; KEY="$4"; MAINT="$5"; GIT_TOP="$6"; GIT_COMMON="$7"; shift 7
mount --rbind /dev "$R/dev"
mount -t proc proc "$R/proc"
mount --rbind /sys "$R/sys"
for d in "$GIT_TOP" "$GIT_COMMON"; do
  [ -n "$d" ] || continue
  mkdir -p "$R$d"
  mount --bind "$d" "$R$d"
  mount -o remount,bind,ro "$R$d"
done
mkdir -p "$R$REPO" "$R$QT"
mount --bind "$REPO" "$R$REPO"
mount --bind "$QT" "$R$QT"
mount -o remount,bind,ro "$R$QT"
rm -f "$R/etc/resolv.conf"; cp -L /etc/resolv.conf "$R/etc/resolv.conf"
KEY_ENV=""
if [ -n "$KEY" ]; then
  mkdir -p "$R/run/beebeep-signing-key"
  mount -t tmpfs -o size=64k,mode=0700 tmpfs "$R/run/beebeep-signing-key"
  : > "$R/run/beebeep-signing-key/key.pem"
  mount --bind "$KEY" "$R/run/beebeep-signing-key/key.pem"
  mount -o remount,bind,ro "$R/run/beebeep-signing-key/key.pem"
  KEY_ENV=BEEBEEP_PLUGIN_SIGNING_KEY=/run/beebeep-signing-key/key.pem
fi
exec /usr/sbin/chroot "$R" /usr/bin/env -i PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin \
  HOME=/root TERM=dumb LANG=C.UTF-8 $KEY_ENV "BEEBEEP_PACKAGE_MAINTAINER=$MAINT" \
  "$REPO/scripts/deploy_linux_ubuntu2204.sh" --inside --qt "$QT" "$@"
' _ "$ROOTFS_DIR" "$REPO_DIR" "$QT_DIR" "$KEY_TO_MOUNT" "$MAINTAINER" "$GIT_TOP" "$GIT_COMMON" "${ONLY_ARGS[@]}" "${UNSIGNED_ARGS[@]}" "${DIRTY_ARGS[@]}"
