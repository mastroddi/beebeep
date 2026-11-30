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

# Re-signing the APK with one development key shared by every machine that
# builds it, when the key is on this machine: so that an APK built anywhere
# updates the one already on a phone in place. Gradle signs a Debug APK with
# the machine's own ~/.android/debug.keystore, a different key on each
# machine, and Android refuses an update signed by another key unless the app
# is uninstalled first, its data with it. Without the key the APK keeps
# Gradle's debug signature.
#
# The key: BEEBEEP_ANDROID_DEV_KEYSTORE (a cache path), else the variable of
# the same name in the environment, else <home>/.config/beebeep/android-dev.keystore,
# beside the plugin signing key. Its password is the file beside it,
# <keystore>.password; the key's alias is android-dev. **Deliberately a
# step after Qt's own packaging, not QT_ANDROID_SIGN_APK**: that one reads
# the keystore's path and passwords from the environment of every build,
# which a configure cannot set once for all; apksigner reads the password
# from its file here. It re-signs the aligned APK in place (Gradle has
# already zipaligned it) and verifies it in the same step: a failure fails
# the build, never leaves a half-signed package behind.

set(BEEBEEP_ANDROID_DEV_KEYSTORE "${BEEBEEP_USER_HOME}/.config/beebeep/android-dev.keystore" CACHE FILEPATH
  "The keystore every APK is re-signed with after packaging, when the file and its .password exist")

set(BEEBEEP_ANDROID_DEV_KEYSTORE_IN_USE "")
foreach(candidate "${BEEBEEP_ANDROID_DEV_KEYSTORE}" "$ENV{BEEBEEP_ANDROID_DEV_KEYSTORE}" "${BEEBEEP_USER_HOME}/.config/beebeep/android-dev.keystore")
  if(NOT candidate STREQUAL "" AND EXISTS "${candidate}" AND EXISTS "${candidate}.password")
    set(BEEBEEP_ANDROID_DEV_KEYSTORE_IN_USE "${candidate}")
    break()
  endif()
endforeach()

# apksigner from the newest build-tools of the SDK the build uses
# (apksigner.bat on Windows).
set(beebeep_build_tools_dirs "")
if(ANDROID_SDK_ROOT)
  file(GLOB beebeep_build_tools_dirs LIST_DIRECTORIES true "${ANDROID_SDK_ROOT}/build-tools/*")
  list(SORT beebeep_build_tools_dirs COMPARE NATURAL ORDER DESCENDING)
endif()
find_program(BEEBEEP_APKSIGNER NAMES apksigner apksigner.bat HINTS ${beebeep_build_tools_dirs} NO_DEFAULT_PATH
  DOC "The SDK's apksigner, which re-signs the APK with the shared development key")

if(BEEBEEP_ANDROID_DEV_KEYSTORE_IN_USE STREQUAL "")
  message(STATUS "No shared Android development key (BEEBEEP_ANDROID_DEV_KEYSTORE, ~/.config/beebeep/android-dev.keystore and its .password): the APK keeps Gradle's debug signature")
elseif(NOT BEEBEEP_APKSIGNER)
  message(STATUS "No apksigner in the SDK's build-tools: the APK keeps Gradle's debug signature")
  set(BEEBEEP_ANDROID_DEV_KEYSTORE_IN_USE "")
else()
  message(STATUS "APK re-signed after packaging with ${BEEBEEP_ANDROID_DEV_KEYSTORE_IN_USE}")
  # The password file is a secret: say so when others can read it (POSIX only).
  if(NOT CMAKE_HOST_WIN32)
    execute_process(COMMAND stat -c %a "${BEEBEEP_ANDROID_DEV_KEYSTORE_IN_USE}.password"
      OUTPUT_VARIABLE beebeep_password_mode OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET RESULT_VARIABLE beebeep_stat_result)
    if(NOT beebeep_stat_result EQUAL 0)
      execute_process(COMMAND stat -f %Lp "${BEEBEEP_ANDROID_DEV_KEYSTORE_IN_USE}.password"
        OUTPUT_VARIABLE beebeep_password_mode OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    endif()
    if(beebeep_password_mode MATCHES "[1-7]$|[1-7].$")
      message(WARNING "${BEEBEEP_ANDROID_DEV_KEYSTORE_IN_USE}.password is readable by others (mode ${beebeep_password_mode}): chmod 600 it")
    endif()
  endif()
endif()

# beebeep_sign_android_package( <target> ): re-signs <target>'s APK after
# <target>_make_apk, when a key is in use. Qt creates that target when it
# finalizes <target> at the end of the directory, a call it may defer again
# behind others; so the step is attached by a deferred call that defers
# itself again, a few times at most, until the target exists.
function(beebeep_sign_android_package target)
  if(BEEBEEP_ANDROID_DEV_KEYSTORE_IN_USE STREQUAL "")
    return()
  endif()
  cmake_language(EVAL CODE "cmake_language(DEFER CALL _beebeep_attach_android_signing ${target} 10)")
endfunction()

function(_beebeep_attach_android_signing target tries_left)
  if(NOT TARGET ${target}_make_apk)
    if(tries_left GREATER 0)
      math(EXPR tries_left "${tries_left} - 1")
      cmake_language(EVAL CODE "cmake_language(DEFER CALL _beebeep_attach_android_signing ${target} ${tries_left})")
    else()
      message(WARNING "No ${target}_make_apk target: the APK keeps Gradle's debug signature")
    endif()
    return()
  endif()
  set(apk "${CMAKE_CURRENT_BINARY_DIR}/android-build/${target}.apk")
  add_custom_command(TARGET ${target}_make_apk POST_BUILD
    COMMAND "${BEEBEEP_APKSIGNER}" sign --ks "${BEEBEEP_ANDROID_DEV_KEYSTORE_IN_USE}" --ks-key-alias android-dev
            --ks-pass "file:${BEEBEEP_ANDROID_DEV_KEYSTORE_IN_USE}.password" "${apk}"
    COMMAND "${BEEBEEP_APKSIGNER}" verify "${apk}"
    COMMENT "Re-signing ${target}.apk with the shared development key"
    VERBATIM
  )
endfunction()
