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
# Builds static OpenSSL libraries for every Apple target BeeBEEP ships on,
# from the official release tarball, pinned to a version and its SHA-256:
#
#   <output dir>/openssl-<version>/macos/          arm64 + x86_64
#   <output dir>/openssl-<version>/ios-device/     arm64
#   <output dir>/openssl-<version>/ios-simulator/  arm64 + x86_64
#
# each with include/ and lib/libssl.a + lib/libcrypto.a, the layout CMake's
# FindOpenSSL expects under OPENSSL_ROOT_DIR. The root CMakeLists.txt picks
# the right one from BEEBEEP_OPENSSL_APPLE_DIR.
#
# Deliberately static, and deliberately not Homebrew's: Homebrew builds for
# the running macOS and arch only (arm64, minimum macOS 26 at the time of
# writing), so a bundle carrying its dylib would not start on an older Mac
# or an Intel one, and iOS has no OpenSSL at all. Minimum OS versions follow
# Qt 6.12's own (QT_SUPPORTED_MIN_MACOS_VERSION / QT_SUPPORTED_MIN_IOS_VERSION).
#
# Usage: scripts/build_openssl_apple.sh [output dir]
#   default output dir: $HOME/Sources/openssl-apple

set -euo pipefail

OPENSSL_VERSION="3.5.8"
OPENSSL_SHA256="a8f84a39918ec6415ce765d9b429d313ba97b8143169c172e734b9514464f5b2"
OPENSSL_URL="https://github.com/openssl/openssl/releases/download/openssl-${OPENSSL_VERSION}/openssl-${OPENSSL_VERSION}.tar.gz"

MACOS_MIN_VERSION="14.4"
IOS_MIN_VERSION="18.0"

# no-shared: static libraries only. no-module: the legacy provider is built
# into libcrypto instead of a loadable module an iOS app could not load.
CONFIGURE_OPTIONS=( no-shared no-module no-tests no-docs no-apps )

OUTPUT_ROOT="${1:-$HOME/Sources/openssl-apple}"
OUTPUT_DIR="${OUTPUT_ROOT}/openssl-${OPENSSL_VERSION}"
JOBS="$( sysctl -n hw.ncpu )"

WORK_DIR="$( mktemp -d -t beebeep-openssl )"
trap 'rm -rf "${WORK_DIR}"' EXIT

log()
{
  echo "==> $*"
}

download_and_verify()
{
  local tarball="${WORK_DIR}/openssl-${OPENSSL_VERSION}.tar.gz"
  log "Downloading OpenSSL ${OPENSSL_VERSION}"
  curl -fsSL -o "${tarball}" "${OPENSSL_URL}"

  local actual_sha256
  actual_sha256="$( shasum -a 256 "${tarball}" | cut -d ' ' -f 1 )"
  if [ "${actual_sha256}" != "${OPENSSL_SHA256}" ]; then
    echo "SHA-256 mismatch for ${tarball}: expected ${OPENSSL_SHA256}, got ${actual_sha256}" >&2
    exit 1
  fi
  log "SHA-256 verified"
}

# build_slice <name> <configure target> <extra cflags>
# Builds one architecture into ${WORK_DIR}/install/<name>.
build_slice()
{
  local name="$1"
  local target="$2"
  local cflags="$3"
  local source_dir="${WORK_DIR}/src-${name}"
  local install_dir="${WORK_DIR}/install/${name}"

  log "Building ${name} (${target})"
  mkdir -p "${source_dir}"
  tar -xzf "${WORK_DIR}/openssl-${OPENSSL_VERSION}.tar.gz" -C "${source_dir}" --strip-components 1

  (
    cd "${source_dir}"
    ./Configure "${target}" "${CONFIGURE_OPTIONS[@]}" --prefix="${install_dir}" --libdir=lib ${cflags} > "${WORK_DIR}/${name}-configure.log" 2>&1
    make -j "${JOBS}" build_libs > "${WORK_DIR}/${name}-build.log" 2>&1
    make install_dev > "${WORK_DIR}/${name}-install.log" 2>&1
  ) || { echo "Building ${name} failed; last log lines:" >&2; tail -20 "${WORK_DIR}/${name}"-*.log >&2; exit 1; }
}

# merge_slices <platform> <slice>...
# Writes <output dir>/<platform>: fat static libraries, and one include tree.
# A header that differs between slices (configuration.h, where the RC4 type
# depends on the target) becomes a small dispatcher over per-arch copies.
merge_slices()
{
  local platform="$1"
  shift
  local slices=( "$@" )
  local first="${WORK_DIR}/install/${slices[0]}"
  local destination="${OUTPUT_DIR}/${platform}"

  log "Assembling ${platform} from: ${slices[*]}"
  rm -rf "${destination}"
  mkdir -p "${destination}/lib"
  cp -R "${first}/include" "${destination}/include"

  local library
  for library in libssl.a libcrypto.a; do
    if [ "${#slices[@]}" -eq 1 ]; then
      cp "${first}/lib/${library}" "${destination}/lib/${library}"
    else
      local inputs=()
      local slice
      for slice in "${slices[@]}"; do
        inputs+=( "${WORK_DIR}/install/${slice}/lib/${library}" )
      done
      lipo -create "${inputs[@]}" -output "${destination}/lib/${library}"
    fi
  done

  [ "${#slices[@]}" -eq 1 ] && return

  local header
  while IFS= read -r header; do
    local relative="${header#${first}/include/}"
    local differs=0
    local slice
    for slice in "${slices[@]:1}"; do
      cmp -s "${header}" "${WORK_DIR}/install/${slice}/include/${relative}" || differs=1
    done
    [ "${differs}" -eq 0 ] && continue

    log "  ${relative} differs between slices: writing a per-arch dispatcher"
    local base="${relative%.h}"
    local file_name
    file_name="$( basename "${base}" )"
    local dispatcher="${destination}/include/${relative}"
    {
      echo "/* Generated by BeeBEEP's scripts/build_openssl_apple.sh: per-architecture copies. */"
      local first_branch=1
      for slice in "${slices[@]}"; do
        local arch="${slice##*-}"
        cp "${WORK_DIR}/install/${slice}/include/${relative}" "${destination}/include/${base}_${arch}.h"
        local condition="defined(__x86_64__)"
        [ "${arch}" = "arm64" ] && condition="defined(__arm64__) || defined(__aarch64__)"
        if [ "${first_branch}" -eq 1 ]; then
          echo "#if ${condition}"
          first_branch=0
        else
          echo "#elif ${condition}"
        fi
        echo "#  include \"${file_name}_${arch}.h\""
      done
      echo "#else"
      echo "#  error \"Unsupported architecture for this OpenSSL build\""
      echo "#endif"
    } > "${dispatcher}"
  done < <( find "${first}/include" -type f -name '*.h' )
}

main()
{
  download_and_verify

  build_slice macos-arm64         darwin64-arm64-cc         "-mmacosx-version-min=${MACOS_MIN_VERSION}"
  build_slice macos-x86_64        darwin64-x86_64-cc        "-mmacosx-version-min=${MACOS_MIN_VERSION}"
  build_slice ios-device-arm64    ios64-xcrun               "-mios-version-min=${IOS_MIN_VERSION}"
  build_slice ios-simulator-arm64 iossimulator-arm64-xcrun  "-mios-simulator-version-min=${IOS_MIN_VERSION}"
  build_slice ios-simulator-x86_64 iossimulator-x86_64-xcrun "-mios-simulator-version-min=${IOS_MIN_VERSION}"

  merge_slices macos         macos-arm64 macos-x86_64
  merge_slices ios-device    ios-device-arm64
  merge_slices ios-simulator ios-simulator-arm64 ios-simulator-x86_64

  echo "${OPENSSL_VERSION}" > "${OUTPUT_DIR}/VERSION"
  log "Done: ${OUTPUT_DIR}"
  log "Configure with -DBEEBEEP_OPENSSL_APPLE_DIR=${OUTPUT_DIR}"
}

main
