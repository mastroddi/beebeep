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
# Resolves the Android prebuilt OpenSSL 3.x shared libraries (as provided by
# https://github.com/KDAB/android_openssl) and links them against a target,
# bundling them into the APK. Shared by every target that needs OpenSSL on
# Android (the app itself, the test suite, ...) so the resolution logic
# lives in exactly one place instead of drifting between CMakeLists.txt files.
#
# Expected layout:
#   <root>/ssl_3/include
#   <root>/ssl_3/<ABI>/libssl_3.so
#   <root>/ssl_3/<ABI>/libcrypto_3.so
#
# ######################################################################

function(beebeep_link_android_openssl target)
  # 1. Dynamically resolve OpenSSL root directory from environment or SDK paths.
  set(ANDROID_OPENSSL_ROOT_DIR "" CACHE PATH "Android OpenSSL Root Directory")

  if(DEFINED ENV{ANDROID_OPENSSL_PATH} AND EXISTS "$ENV{ANDROID_OPENSSL_PATH}")
    set(ANDROID_OPENSSL_ROOT_DIR "$ENV{ANDROID_OPENSSL_PATH}")
  elseif(DEFINED ENV{ANDROID_SDK_ROOT} AND EXISTS "$ENV{ANDROID_SDK_ROOT}/android_openssl")
    set(ANDROID_OPENSSL_ROOT_DIR "$ENV{ANDROID_SDK_ROOT}/android_openssl")
  elseif(DEFINED ENV{ANDROID_HOME} AND EXISTS "$ENV{ANDROID_HOME}/android_openssl")
    set(ANDROID_OPENSSL_ROOT_DIR "$ENV{ANDROID_HOME}/android_openssl")
  endif()

  if(NOT ANDROID_OPENSSL_ROOT_DIR)
    message(FATAL_ERROR "Android OpenSSL root directory not found. Set ANDROID_OPENSSL_PATH, "
                         "or place it under $ANDROID_SDK_ROOT/android_openssl or $ANDROID_HOME/android_openssl.")
  endif()

  # 2. Export OpenSSL headers directory to the target's include paths.
  set(OPENSSL_INCLUDE_DIR "${ANDROID_OPENSSL_ROOT_DIR}/ssl_3/include")
  if(NOT EXISTS "${OPENSSL_INCLUDE_DIR}")
    message(FATAL_ERROR "OpenSSL include directory not found at: ${OPENSSL_INCLUDE_DIR}")
  endif()
  message(STATUS "[${target}] Adding OpenSSL include directory: ${OPENSSL_INCLUDE_DIR}")
  target_include_directories(${target} PRIVATE "${OPENSSL_INCLUDE_DIR}")

  # 3. Locate the prebuilt shared libraries for the active ABI. Linked directly
  # (no intermediate android_openssl.cmake target) so there is exactly one
  # place that resolves these paths, used both for linking and for step 4.
  set(OPENSSL_ABI_LIB_DIR "${ANDROID_OPENSSL_ROOT_DIR}/ssl_3/${ANDROID_ABI}")
  set(ANDROID_LIBCRYPTO "${OPENSSL_ABI_LIB_DIR}/libcrypto_3.so")
  set(ANDROID_LIBSSL "${OPENSSL_ABI_LIB_DIR}/libssl_3.so")

  if(NOT EXISTS "${ANDROID_LIBCRYPTO}" OR NOT EXISTS "${ANDROID_LIBSSL}")
    message(FATAL_ERROR "Could not find OpenSSL shared libraries at: ${OPENSSL_ABI_LIB_DIR}")
  endif()

  message(STATUS "[${target}] Linking OpenSSL shared libs for ${ANDROID_ABI}:")
  message(STATUS "  Crypto: ${ANDROID_LIBCRYPTO}")
  message(STATUS "  SSL:    ${ANDROID_LIBSSL}")
  target_link_libraries(${target} PRIVATE "${ANDROID_LIBSSL}" "${ANDROID_LIBCRYPTO}")

  # 4. Bundle both shared libraries inside the APK. target_link_libraries alone
  # only satisfies the linker at build time: without this property,
  # androiddeployqt does not know to copy libssl_3.so/libcrypto_3.so into the
  # APK's lib/<ABI>/ folder, and the app links fine but throws
  # java.lang.UnsatisfiedLinkError at first launch on device.
  set_property(TARGET ${target} APPEND PROPERTY QT_ANDROID_EXTRA_LIBS
    "${ANDROID_LIBSSL}"
    "${ANDROID_LIBCRYPTO}"
  )
endfunction()
