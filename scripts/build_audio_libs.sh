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
# Builds the static audio libraries of the call plugin and of the voice
# notes, from the official release tarballs, each pinned to a version and its
# SHA-256 -- for the machine it runs on (Linux or macOS, its own
# architecture), or for Android:
#
#   libopus                 the codec, with its optional neural parts (DRED,
#                           OSCE) compiled in -- switched on at run time only
#   libogg                  the container of a voice note
#   webrtc-audio-processing echo cancellation (AEC3), noise suppression and
#                           gain control; abseil-cpp comes with it, static,
#                           through its meson wrap
#
# into one prefix per target:
#
#   <output dir>/audio-libs-<os>-<arch>/       include/, lib/*.a, lib/pkgconfig/
#   <output dir>/audio-libs-android-<abi>/     the same, with --android
#
# Deliberately static and from source, never the distribution's packages:
# Debian 12 ships webrtc-audio-processing 0.3 (no AEC3) and opus 1.3.1 (no
# neural parts), and the plugin must carry the same versions on every
# platform. Needs cmake, ninja, meson >= 0.63, pkg-config, curl and xz, and
# the network the first time (the tarballs and abseil's wrap); the
# downloads are kept in <output dir>/downloads and checked again each run.
# Windows has its twin, scripts/build_audio_libs.ps1, with the same pins
# and SHA-256: **a version bump touches both scripts**.
#
# **Android**: --android <abi> builds for one of arm64-v8a, armeabi-v7a,
# x86_64 and x86, --android all for the four. The NDK is the one Qt for
# Android is built with, ANDROID_NDK_REVISION below: ANDROID_NDK_ROOT, or
# <ANDROID_SDK_ROOT>/ndk/<revision> (ANDROID_HOME where ANDROID_SDK_ROOT is
# unset); another revision stops the script, since the APK carries Qt's
# libc++_shared.so and the C++ archive must be compiled against the same
# one. The API level is the app's minimum, QT_ANDROID_MIN_SDK_VERSION in
# CMakeLists.txt beside this folder: the two move together. opus and ogg
# through the NDK's CMake toolchain, webrtc through a meson cross file the
# script writes into its work folder (the NDK's clang, whose default C++
# library is libc++_shared, Qt's ANDROID_STL).
#
# **macOS**: built for macOS 14.4 and newer (MACOSX_DEPLOYMENT_TARGET, the
# oldest macOS Qt 6.12 and BeeBEEP run on) -- left to itself clang takes
# the SDK's version, and a plugin linking the archives would refuse an
# older macOS. --macos-arch x86_64 (or arm64) builds for the other
# architecture of a Mac, CMake and meson told the target as a cross build;
# --macos-arch universal builds both and joins each archive with lipo into
# audio-libs-macos-universal.
#
# Usage: scripts/build_audio_libs.sh [--android <abi>|all] [--macos-arch arm64|x86_64|universal] [--jobs N] [output dir]
#   default output dir: $HOME/Sources/beebeep-audio-libs
#   default jobs: every core of the machine

set -euo pipefail
# A failure inside $( ... ) stops the script too -- where bash has the
# option: macOS's own bash is 3.2, which lacks it.
shopt -s inherit_errexit 2>/dev/null || true

OPUS_VERSION="1.6.1"
OPUS_SHA256="6ffcb593207be92584df15b32466ed64bbec99109f007c82205f0194572411a1"
OPUS_URL="https://downloads.xiph.org/releases/opus/opus-${OPUS_VERSION}.tar.gz"

OGG_VERSION="1.3.6"
OGG_SHA256="5c8253428e181840cd20d41f3ca16557a9cc04bad4a3d04cce84808677fa1061"
OGG_URL="https://downloads.xiph.org/releases/ogg/libogg-${OGG_VERSION}.tar.xz"

APM_VERSION="2.1"
APM_SHA256="ae9302824b2038d394f10213cab05312c564a038434269f11dbf68f511f9f9fe"
APM_URL="https://freedesktop.org/software/pulseaudio/webrtc-audio-processing/webrtc-audio-processing-${APM_VERSION}.tar.xz"

ANDROID_NDK_REVISION="27.2.12479018"
ANDROID_ALL_ABIS=(arm64-v8a armeabi-v7a x86_64 x86)

usage()
{
  echo "Usage: $0 [--android <abi>|all] [--macos-arch arm64|x86_64|universal] [--jobs N] [output dir]" >&2
  echo "  <abi>: ${ANDROID_ALL_ABIS[*]}" >&2
  exit "$1"
}

OUTPUT_ROOT="$HOME/Sources/beebeep-audio-libs"
ANDROID_ABIS=()
MACOS_ARCH=""
JOBS=""
while (( $# > 0 )); do
  case "$1" in
    --android)
      (( $# > 1 )) || usage 1
      if [[ "$2" == "all" ]]; then
        ANDROID_ABIS=("${ANDROID_ALL_ABIS[@]}")
      elif [[ " ${ANDROID_ALL_ABIS[*]} " == *" $2 "* ]]; then
        ANDROID_ABIS=("$2")
      else
        echo "Unknown Android ABI $2." >&2
        usage 1
      fi
      shift 2 ;;
    --macos-arch)
      (( $# > 1 )) && [[ "$2" =~ ^(arm64|x86_64|universal)$ ]] || usage 1
      MACOS_ARCH="$2"
      shift 2 ;;
    --jobs)
      (( $# > 1 )) && [[ "$2" =~ ^[1-9][0-9]*$ ]] || usage 1
      JOBS="$2"
      shift 2 ;;
    -h|--help) usage 0 ;;
    -*) echo "Unknown option $1." >&2; usage 1 ;;
    *) OUTPUT_ROOT="$1"; shift ;;
  esac
done

case "$(uname -s)" in
  Linux)  HOST_OS="linux";  HOST_JOBS="$(nproc)" ;;
  Darwin) HOST_OS="macos";  HOST_JOBS="$(sysctl -n hw.ncpu)" ;;
  *) echo "Unsupported system $(uname -s): Windows has its own script, build_audio_libs.ps1." >&2; exit 1 ;;
esac
HOST_ARCH="$(uname -m)"
JOBS="${JOBS:-${HOST_JOBS}}"
if [[ -n "${MACOS_ARCH}" ]] && [[ "${HOST_OS}" != "macos" || ${#ANDROID_ABIS[@]} -gt 0 ]]; then
  echo "--macos-arch is for a macOS build on a Mac, not with --android." >&2
  exit 1
fi
# The oldest macOS the archives run on: Qt 6.12's minimum, as BeeBEEP's
# CMAKE_OSX_DEPLOYMENT_TARGET (CMake, meson and clang all read it).
if [[ "${HOST_OS}" == "macos" ]] && (( ${#ANDROID_ABIS[@]} == 0 )); then
  export MACOSX_DEPLOYMENT_TARGET="${MACOSX_DEPLOYMENT_TARGET:-14.4}"
fi
DOWNLOADS="${OUTPUT_ROOT}/downloads"

for tool in cmake ninja meson pkg-config curl xz; do
  if ! command -v "${tool}" >/dev/null; then
    if [[ "${HOST_OS}" == "macos" ]]; then
      echo "Missing ${tool}: install it first (Homebrew: brew install meson pkg-config xz; cmake and ninja also come in the Tools folder of Qt's installer)." >&2
    else
      echo "Missing ${tool}: install it first (Debian or Ubuntu: sudo apt install meson ninja-build cmake pkg-config curl xz-utils)." >&2
    fi
    exit 1
  fi
done

# The NDK, its revision and the API level, checked before anything is
# downloaded or removed.
if (( ${#ANDROID_ABIS[@]} > 0 )); then
  ANDROID_SDK="${ANDROID_SDK_ROOT:-${ANDROID_HOME:-}}"
  if [[ -n "${ANDROID_NDK_ROOT:-}" ]]; then
    NDK="${ANDROID_NDK_ROOT}"
  elif [[ -n "${ANDROID_SDK}" ]]; then
    NDK="${ANDROID_SDK}/ndk/${ANDROID_NDK_REVISION}"
  else
    echo "Neither ANDROID_NDK_ROOT nor ANDROID_SDK_ROOT is set: say where the NDK ${ANDROID_NDK_REVISION} is." >&2
    exit 1
  fi
  if [[ ! -f "${NDK}/source.properties" ]]; then
    echo "No NDK in ${NDK}: install NDK ${ANDROID_NDK_REVISION}, the one Qt for Android is built with." >&2
    exit 1
  fi
  NDK_FOUND_REVISION="$(sed -n 's/^Pkg\.Revision *= *//p' "${NDK}/source.properties" | tr -d '\r')"
  if [[ "${NDK_FOUND_REVISION}" != "${ANDROID_NDK_REVISION}" ]]; then
    echo "The NDK in ${NDK} is ${NDK_FOUND_REVISION}, not ${ANDROID_NDK_REVISION}, the one Qt for Android is built with." >&2
    exit 1
  fi
  NDK_TOOLCHAIN="$(echo "${NDK}"/toolchains/llvm/prebuilt/*)"
  if [[ ! -x "${NDK_TOOLCHAIN}/bin/clang" ]]; then
    echo "No clang in ${NDK_TOOLCHAIN}/bin." >&2
    exit 1
  fi
  SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
  ANDROID_API="$(sed -n 's/.*QT_ANDROID_MIN_SDK_VERSION "\([0-9][0-9]*\)".*/\1/p' "${SCRIPT_DIR}/../CMakeLists.txt" | head -1)"
  if [[ -z "${ANDROID_API}" ]]; then
    echo "No QT_ANDROID_MIN_SDK_VERSION in ${SCRIPT_DIR}/../CMakeLists.txt." >&2
    exit 1
  fi
fi

sha256_of()
{
  if command -v sha256sum >/dev/null; then
    sha256sum "$1" | awk '{print $1}'
  else
    shasum -a 256 "$1" | awk '{print $1}'
  fi
}

# Downloads $1 into the downloads folder unless already there, then checks
# it against $2: a mismatch deletes that one file and stops. A failed
# transfer is retried: downloads.xiph.org drops a TLS handshake now and then
# (curl's exit 35), and one dropped handshake must not cost a build.
fetch()
{
  local url="$1" expected="$2"
  local file="${DOWNLOADS}/${url##*/}"
  mkdir -p "${DOWNLOADS}"
  if [[ ! -f "${file}" ]]; then
    echo "Downloading ${url}"
    curl -sSfL --retry 5 --retry-delay 10 --retry-all-errors -o "${file}.part" "${url}"
    mv "${file}.part" "${file}"
  fi
  local actual
  actual="$(sha256_of "${file}")"
  if [[ "${actual}" != "${expected}" ]]; then
    echo "SHA-256 mismatch for ${file}: expected ${expected}, got ${actual}" >&2
    rm -f -- "${file}"
    exit 1
  fi
  echo "${file}"
}

# Unpacks a checked tarball into a fresh folder under $3 and prints the
# source folder it contains.
unpack()
{
  local file="$1" name="$2" work="$3"
  rm -rf -- "${work}/${name}"
  mkdir -p "${work}/${name}"
  tar -xf "${file}" -C "${work}/${name}"
  echo "${work}/${name}/$(ls "${work}/${name}")"
}

# Every download checked before anything is removed: a failure here
# leaves a working prefix as it was.
OPUS_TARBALL="$(fetch "${OPUS_URL}" "${OPUS_SHA256}" | tail -1)"
OGG_TARBALL="$(fetch "${OGG_URL}" "${OGG_SHA256}" | tail -1)"
APM_TARBALL="$(fetch "${APM_URL}" "${APM_SHA256}" | tail -1)"

# Builds the three libraries into the prefix $1, working in $2; the CMake
# arguments CMAKE_TARGET_ARGS and the meson ones MESON_TARGET_ARGS (arrays)
# say what they are built for -- both empty for the machine itself.
build_prefix()
{
  local prefix="$1" work="$2"
  rm -rf -- "${prefix}"
  mkdir -p "${prefix}" "${work}"

  echo "== libopus ${OPUS_VERSION} into ${prefix}"
  local opus_src
  opus_src="$(unpack "${OPUS_TARBALL}" opus "${work}")"
  rm -rf -- "${work}/opus-build"
  # ${a[@]+"${a[@]}"}: macOS's bash 3.2 calls an empty array unbound under set -u.
  cmake -S "${opus_src}" -B "${work}/opus-build" -G Ninja \
    ${CMAKE_TARGET_ARGS[@]+"${CMAKE_TARGET_ARGS[@]}"} \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="${prefix}" \
    -DCMAKE_INSTALL_LIBDIR=lib \
    -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
    -DBUILD_SHARED_LIBS=OFF \
    -DOPUS_BUILD_SHARED_LIBRARY=OFF \
    -DOPUS_BUILD_TESTING=OFF \
    -DOPUS_BUILD_PROGRAMS=OFF \
    -DOPUS_DRED=ON \
    -DOPUS_OSCE=ON
  cmake --build "${work}/opus-build" -j "${JOBS}"
  cmake --install "${work}/opus-build"

  echo "== libogg ${OGG_VERSION} into ${prefix}"
  local ogg_src
  ogg_src="$(unpack "${OGG_TARBALL}" ogg "${work}")"
  rm -rf -- "${work}/ogg-build"
  cmake -S "${ogg_src}" -B "${work}/ogg-build" -G Ninja \
    ${CMAKE_TARGET_ARGS[@]+"${CMAKE_TARGET_ARGS[@]}"} \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="${prefix}" \
    -DCMAKE_INSTALL_LIBDIR=lib \
    -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
    -DBUILD_SHARED_LIBS=OFF \
    -DINSTALL_DOCS=OFF \
    -DBUILD_TESTING=OFF
  cmake --build "${work}/ogg-build" -j "${JOBS}"
  cmake --install "${work}/ogg-build"

  echo "== webrtc-audio-processing ${APM_VERSION} into ${prefix}"
  local apm_src
  apm_src="$(unpack "${APM_TARBALL}" apm "${work}")"
  # **No export directive in the archive**: webrtc's meson.build compiles
  # every object with WEBRTC_ENABLE_SYMBOL_EXPORT, meant for its shared
  # build, and the plugin linking the static one would export webrtc's and
  # abseil's symbols (dllexport on Windows; the ps1 drops it the same way).
  grep -v -- "-DWEBRTC_ENABLE_SYMBOL_EXPORT" "${apm_src}/meson.build" > "${apm_src}/meson.build.new"
  mv -- "${apm_src}/meson.build.new" "${apm_src}/meson.build"
  rm -rf -- "${work}/apm-build"
  # --force-fallback-for: abseil always from the wrap, static, never a system
  # copy of another version that would then be needed at run time too.
  meson setup "${work}/apm-build" "${apm_src}" \
    ${MESON_TARGET_ARGS[@]+"${MESON_TARGET_ARGS[@]}"} \
    --prefix="${prefix}" \
    --libdir=lib \
    --buildtype=release \
    --default-library=static \
    -Db_pie=true \
    --force-fallback-for=abseil-cpp
  meson compile -C "${work}/apm-build" -j "${JOBS}"
  meson install -C "${work}/apm-build"

  echo
  echo "Built into ${prefix}:"
  ls -l "${prefix}/lib"/*.a
}

# Writes the meson cross file for the ABI $1 into $2: the NDK's clang
# wrappers named by target and API level, its LLVM binutils, and no
# pkg-config -- nothing of the machine's own libraries can leak in.
write_android_cross_file()
{
  local abi="$1" file="$2"
  local triple cpu_family cpu
  case "${abi}" in
    arm64-v8a)   triple="aarch64-linux-android";     cpu_family="aarch64"; cpu="armv8-a" ;;
    armeabi-v7a) triple="armv7a-linux-androideabi";  cpu_family="arm";     cpu="armv7-a" ;;
    x86_64)      triple="x86_64-linux-android";      cpu_family="x86_64";  cpu="x86_64" ;;
    x86)         triple="i686-linux-android";        cpu_family="x86";     cpu="i686" ;;
  esac
  local bin="${NDK_TOOLCHAIN}/bin"
  cat > "${file}" <<CROSS
[binaries]
c = '${bin}/${triple}${ANDROID_API}-clang'
cpp = '${bin}/${triple}${ANDROID_API}-clang++'
ar = '${bin}/llvm-ar'
ranlib = '${bin}/llvm-ranlib'
strip = '${bin}/llvm-strip'

[host_machine]
system = 'android'
cpu_family = '${cpu_family}'
cpu = '${cpu}'
endian = 'little'
CROSS
}

# Writes the meson cross file for the macOS architecture $1 into $2: the
# machine's own clang, told the architecture.
write_macos_cross_file()
{
  local arch="$1" file="$2" cpu_family="$1"
  [[ "${arch}" == "arm64" ]] && cpu_family="aarch64"
  cat > "${file}" <<CROSS
[binaries]
c = ['cc', '-arch', '${arch}']
cpp = ['c++', '-arch', '${arch}']
objc = ['cc', '-arch', '${arch}']
objcpp = ['c++', '-arch', '${arch}']
ar = 'ar'
strip = 'strip'

[host_machine]
system = 'darwin'
cpu_family = '${cpu_family}'
cpu = '${arch}'
endian = 'little'
CROSS
}

# Builds the macOS prefix for the architecture $1: natively for the Mac's
# own, as a cross build for the other one (opus picks its CPU code by
# CMAKE_SYSTEM_PROCESSOR, which CMAKE_OSX_ARCHITECTURES alone leaves at the
# machine's).
build_macos_arch()
{
  local arch="$1"
  local work="${OUTPUT_ROOT}/work-macos-${arch}"
  CMAKE_TARGET_ARGS=()
  MESON_TARGET_ARGS=()
  if [[ "${arch}" != "${HOST_ARCH}" ]]; then
    mkdir -p "${work}"
    write_macos_cross_file "${arch}" "${work}/meson-cross.ini"
    CMAKE_TARGET_ARGS=(-DCMAKE_SYSTEM_NAME=Darwin -DCMAKE_SYSTEM_PROCESSOR="${arch}" -DCMAKE_OSX_ARCHITECTURES="${arch}")
    MESON_TARGET_ARGS=(--cross-file "${work}/meson-cross.ini")
  fi
  # NEON by name, as on Android: Apple silicon has it, meson's "auto" builds none.
  [[ "${arch}" == "arm64" ]] && MESON_TARGET_ARGS+=(-Dneon=enabled)
  build_prefix "${OUTPUT_ROOT}/audio-libs-macos-${arch}" "${work}"
}

if (( ${#ANDROID_ABIS[@]} == 0 )); then
  if [[ -z "${MACOS_ARCH}" ]]; then
    CMAKE_TARGET_ARGS=()
    MESON_TARGET_ARGS=()
    # A desktop arm64 (Linux aarch64, a Mac without --macos-arch): NEON by name, as below.
    [[ "${HOST_ARCH}" == "arm64" || "${HOST_ARCH}" == "aarch64" ]] && MESON_TARGET_ARGS+=(-Dneon=enabled)
    build_prefix "${OUTPUT_ROOT}/audio-libs-${HOST_OS}-${HOST_ARCH}" "${OUTPUT_ROOT}/work-${HOST_OS}-${HOST_ARCH}"
  elif [[ "${MACOS_ARCH}" != "universal" ]]; then
    build_macos_arch "${MACOS_ARCH}"
  else
    build_macos_arch arm64
    build_macos_arch x86_64
    # One archive per library for both architectures; the headers and the
    # pkg-config files are the same for both (64-bit, little-endian).
    universal="${OUTPUT_ROOT}/audio-libs-macos-universal"
    rm -rf -- "${universal}"
    mkdir -p "${universal}/lib"
    cp -R "${OUTPUT_ROOT}/audio-libs-macos-arm64/include" "${universal}/include"
    cp -R "${OUTPUT_ROOT}/audio-libs-macos-arm64/lib/pkgconfig" "${universal}/lib/pkgconfig"
    sed -i '' "s|${OUTPUT_ROOT}/audio-libs-macos-arm64|${universal}|g" "${universal}/lib/pkgconfig"/*.pc
    for archive in "${OUTPUT_ROOT}/audio-libs-macos-arm64/lib"/*.a; do
      lipo -create "${archive}" "${OUTPUT_ROOT}/audio-libs-macos-x86_64/lib/$(basename "${archive}")" -output "${universal}/lib/$(basename "${archive}")"
    done
    echo
    echo "Joined into ${universal}:"
    ls -l "${universal}/lib"/*.a
  fi
  exit 0
fi

echo "Android: NDK ${NDK_FOUND_REVISION} in ${NDK}, API level ${ANDROID_API}, ABIs ${ANDROID_ABIS[*]}"
for abi in "${ANDROID_ABIS[@]}"; do
  work="${OUTPUT_ROOT}/work-android-${abi}"
  mkdir -p "${work}"
  write_android_cross_file "${abi}" "${work}/meson-cross.ini"
  CMAKE_TARGET_ARGS=(
    -DCMAKE_TOOLCHAIN_FILE="${NDK}/build/cmake/android.toolchain.cmake"
    -DANDROID_ABI="${abi}"
    -DANDROID_PLATFORM="android-${ANDROID_API}"
    -DANDROID_STL=c++_shared
  )
  MESON_TARGET_ARGS=(--cross-file "${work}/meson-cross.ini")
  # **NEON asked for by name on ARM**: webrtc's meson compiles its NEON code
  # only when the option is "enabled", never on its default "auto". Every
  # arm64 has it (the desktop's too, above), and the NDK's armeabi-v7a
  # assumes it.
  case "${abi}" in
    arm64-v8a|armeabi-v7a) MESON_TARGET_ARGS+=(-Dneon=enabled) ;;
  esac
  build_prefix "${OUTPUT_ROOT}/audio-libs-android-${abi}" "${work}"
done
