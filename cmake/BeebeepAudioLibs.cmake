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
# The static audio libraries of the voice notes and of the call plugin --
# libopus, libogg and webrtc-audio-processing -- as
# scripts/build_audio_libs.sh (build_audio_libs.ps1 on Windows) builds them
# into one prefix, found there with plain find_library()/find_path() and
# offered as imported targets:
#
#   BeebeepAudio::Opus       the codec (<opus.h>)
#   BeebeepAudio::Ogg        the voice note's container (<ogg/ogg.h>)
#   BeebeepAudio::WebRtcApm  echo cancellation, noise suppression, gain
#                            control, abseil inside the same archive
#
# The prefix is BEEBEEP_AUDIO_LIBS_DIR, a cache path seeded from the
# environment variable of the same name, by default
# <home>/Sources/beebeep-audio-libs/audio-libs-<os>-<arch> -- where the
# script writes when given no folder; <home> is BEEBEEP_USER_HOME
# (code/CMakeLists.txt: HOME, or USERPROFILE on Windows), <arch>
# CMAKE_SYSTEM_PROCESSOR (AMD64 on Windows x64), on Android the ABI
# (audio-libs-android-arm64-v8a: the script's --android <abi>), on macOS
# CMAKE_OSX_ARCHITECTURES when it is set -- its one architecture, or
# "universal" for two (the script's --macos-arch). Sets
# BEEBEEP_AUDIO_LIBS_FOUND and, where found, the four versions About lists:
# BEEBEEP_OPUS_VERSION, BEEBEEP_OGG_VERSION, BEEBEEP_WEBRTC_APM_VERSION and
# BEEBEEP_ABSEIL_VERSION (abseil is built inside webrtc-audio-processing's
# archive).
#
# **MSVC: webrtc twice.** A Debug build is /MDd, and a C++ archive built /MD
# refuses to link into it (LNK2038 on RuntimeLibrary and
# _ITERATOR_DEBUG_LEVEL): the Debug configuration takes the prefix's
# lib/debug archive, every other one lib/'s. opus and ogg are C, carry no
# such check, and serve both.
#
# **Deliberately no pkg-config and no system copy**: Windows has no
# pkg-config, and a distribution's own packages are older than what the
# release carries (Debian 12: opus 1.3.1, webrtc-audio-processing 0.3
# without AEC3) -- every platform links the same pinned versions, searched
# only inside the prefix.
#
# **Never required by default**: a configure without them goes on with
# BEEBEEP_AUDIO_LIBS_FOUND off, says so (a warning where a script runs:
# Linux, macOS, Windows, Android -- with the command that builds them; a
# status line where none runs yet: iOS) and leaves out beebeep-audio, its
# runner and the call plugin; the voice notes then record with Qt
# Multimedia's own recorder. So the API reference, a relay-only build and a
# first build from the public tree need nothing more. **A release and the
# CI ask for them** with -DBEEBEEP_REQUIRE_AUDIO_LIBS=ON: missing, the
# configure stops.
#
# ######################################################################

if(WIN32)
  set(beebeep_audio_libs_os "windows")
elseif(APPLE)
  set(beebeep_audio_libs_os "macos")
else()
  set(beebeep_audio_libs_os "linux")
endif()
if(ANDROID)
  set(beebeep_audio_libs_os "android")
elseif(IOS)
  set(beebeep_audio_libs_os "ios")
endif()
set(beebeep_audio_libs_arch "${CMAKE_SYSTEM_PROCESSOR}")
if(ANDROID)
  set(beebeep_audio_libs_arch "${ANDROID_ABI}")
elseif(APPLE AND NOT IOS AND CMAKE_OSX_ARCHITECTURES)
  # CMAKE_SYSTEM_PROCESSOR stays the Mac's own whatever the build is for.
  list(LENGTH CMAKE_OSX_ARCHITECTURES beebeep_audio_libs_arch_count)
  if(beebeep_audio_libs_arch_count GREATER 1)
    set(beebeep_audio_libs_arch "universal")
  else()
    set(beebeep_audio_libs_arch "${CMAKE_OSX_ARCHITECTURES}")
  endif()
endif()
set(beebeep_audio_libs_default "${BEEBEEP_USER_HOME}/Sources/beebeep-audio-libs/audio-libs-${beebeep_audio_libs_os}-${beebeep_audio_libs_arch}")
if(DEFINED ENV{BEEBEEP_AUDIO_LIBS_DIR})
  set(beebeep_audio_libs_default "$ENV{BEEBEEP_AUDIO_LIBS_DIR}")
endif()
option(BEEBEEP_REQUIRE_AUDIO_LIBS "Stop the configure when the audio libraries are missing (releases, CI)" OFF)
set(BEEBEEP_AUDIO_LIBS_DIR "${beebeep_audio_libs_default}" CACHE PATH "Output of scripts/build_audio_libs.sh (.ps1 on Windows): the prefix holding include/ and lib/ of libopus, libogg and webrtc-audio-processing")

# A cache entry each, searched in the prefix alone: a stale result from
# another prefix is cleared when the prefix changes.
if(NOT "${BEEBEEP_AUDIO_LIBS_DIR}" STREQUAL "${BEEBEEP_AUDIO_LIBS_DIR_SEARCHED}")
  foreach(variable IN ITEMS BEEBEEP_OPUS_LIBRARY BEEBEEP_OPUS_INCLUDE_DIR BEEBEEP_OGG_LIBRARY
      BEEBEEP_OGG_INCLUDE_DIR BEEBEEP_WEBRTC_APM_LIBRARY BEEBEEP_WEBRTC_APM_LIBRARY_DEBUG
      BEEBEEP_WEBRTC_APM_INCLUDE_DIR)
    unset(${variable} CACHE)
  endforeach()
  set(BEEBEEP_AUDIO_LIBS_DIR_SEARCHED "${BEEBEEP_AUDIO_LIBS_DIR}" CACHE INTERNAL "")
endif()

set(beebeep_audio_libs_search
  PATHS "${BEEBEEP_AUDIO_LIBS_DIR}"
  NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
find_library(BEEBEEP_OPUS_LIBRARY NAMES opus PATH_SUFFIXES lib lib64 ${beebeep_audio_libs_search})
find_path(BEEBEEP_OPUS_INCLUDE_DIR NAMES opus.h PATH_SUFFIXES include/opus ${beebeep_audio_libs_search})
find_library(BEEBEEP_OGG_LIBRARY NAMES ogg PATH_SUFFIXES lib lib64 ${beebeep_audio_libs_search})
find_path(BEEBEEP_OGG_INCLUDE_DIR NAMES ogg/ogg.h PATH_SUFFIXES include ${beebeep_audio_libs_search})
find_library(BEEBEEP_WEBRTC_APM_LIBRARY NAMES webrtc-audio-processing-2 PATH_SUFFIXES lib ${beebeep_audio_libs_search})
find_path(BEEBEEP_WEBRTC_APM_INCLUDE_DIR NAMES modules/audio_processing/include/audio_processing.h
  PATH_SUFFIXES include/webrtc-audio-processing-2 ${beebeep_audio_libs_search})
if(MSVC)
  find_library(BEEBEEP_WEBRTC_APM_LIBRARY_DEBUG NAMES webrtc-audio-processing-2 PATH_SUFFIXES lib/debug ${beebeep_audio_libs_search})
endif()

if(BEEBEEP_OPUS_LIBRARY AND BEEBEEP_OPUS_INCLUDE_DIR AND BEEBEEP_OGG_LIBRARY AND BEEBEEP_OGG_INCLUDE_DIR
    AND BEEBEEP_WEBRTC_APM_LIBRARY AND BEEBEEP_WEBRTC_APM_INCLUDE_DIR)
  set(BEEBEEP_AUDIO_LIBS_FOUND ON)
else()
  set(BEEBEEP_AUDIO_LIBS_FOUND OFF)
endif()
# A prefix built with -NoDebug serves a Release build only.
set(beebeep_audio_libs_debug_missing OFF)
if(BEEBEEP_AUDIO_LIBS_FOUND AND MSVC AND NOT BEEBEEP_WEBRTC_APM_LIBRARY_DEBUG
    AND (CMAKE_BUILD_TYPE STREQUAL "Debug" OR "Debug" IN_LIST CMAKE_CONFIGURATION_TYPES))
  set(BEEBEEP_AUDIO_LIBS_FOUND OFF)
  set(beebeep_audio_libs_debug_missing ON)
endif()

if(NOT BEEBEEP_AUDIO_LIBS_FOUND)
  if(WIN32)
    get_filename_component(beebeep_audio_libs_script "${CMAKE_CURRENT_LIST_DIR}/../scripts/build_audio_libs.ps1" ABSOLUTE)
    set(beebeep_audio_libs_command "${beebeep_audio_libs_script} [-OutputDir folder]")
  else()
    get_filename_component(beebeep_audio_libs_script "${CMAKE_CURRENT_LIST_DIR}/../scripts/build_audio_libs.sh" ABSOLUTE)
    set(beebeep_audio_libs_command "${beebeep_audio_libs_script} [folder]")
    if(ANDROID)
      set(beebeep_audio_libs_command "${beebeep_audio_libs_script} --android ${ANDROID_ABI} [folder]")
    elseif(APPLE AND NOT IOS AND NOT beebeep_audio_libs_arch STREQUAL CMAKE_HOST_SYSTEM_PROCESSOR)
      set(beebeep_audio_libs_command "${beebeep_audio_libs_script} --macos-arch ${beebeep_audio_libs_arch} [folder]")
    endif()
  endif()
  if(beebeep_audio_libs_debug_missing)
    set(beebeep_audio_libs_missing
      "The audio libraries in BEEBEEP_AUDIO_LIBS_DIR (${BEEBEEP_AUDIO_LIBS_DIR}) have no Debug webrtc-audio-processing "
      "(lib/debug: built with -NoDebug?), and a Debug build cannot link the Release one: "
      "beebeep-audio, its tests and the call plugin are left out, and the voice notes record with Qt Multimedia's recorder.")
  else()
    set(beebeep_audio_libs_missing
      "The audio libraries are not in BEEBEEP_AUDIO_LIBS_DIR (${BEEBEEP_AUDIO_LIBS_DIR}): "
      "beebeep-audio, its tests and the call plugin are left out, and the voice notes record with Qt Multimedia's recorder.")
  endif()
  if(BEEBEEP_REQUIRE_AUDIO_LIBS)
    message(FATAL_ERROR ${beebeep_audio_libs_missing}
      " Build them once with ${beebeep_audio_libs_command}, then configure with "
      "-DBEEBEEP_AUDIO_LIBS_DIR=<folder>/audio-libs-${beebeep_audio_libs_os}-${beebeep_audio_libs_arch}.")
  elseif(NOT beebeep_audio_libs_os STREQUAL "ios")
    message(WARNING ${beebeep_audio_libs_missing}
      " Build them once with ${beebeep_audio_libs_command}.")
  else()
    message(STATUS "Audio libraries not built for ${beebeep_audio_libs_os} yet: beebeep-audio and what links it are left out")
  endif()
  return()
endif()

# The versions About lists, read from what the prefix holds: each
# library's pkg-config file (installed by all three builds, Windows too:
# read here as plain text, never through pkg-config) and abseil's
# absl/base/config.h. **Only read, never required**: one not found leaves
# its version empty, and the library is still listed, without a version.
function(beebeep_audio_libs_pc_version pc_name out_variable)
  set(version "")
  set(pc_file "${BEEBEEP_AUDIO_LIBS_DIR}/lib/pkgconfig/${pc_name}.pc")
  if(EXISTS "${pc_file}")
    file(STRINGS "${pc_file}" version_line REGEX "^Version:" LIMIT_COUNT 1)
    string(REGEX REPLACE "^Version:[ \t]*" "" version "${version_line}")
    string(STRIP "${version}" version)
  endif()
  set(${out_variable} "${version}" PARENT_SCOPE)
endfunction()
beebeep_audio_libs_pc_version(opus BEEBEEP_OPUS_VERSION)
beebeep_audio_libs_pc_version(ogg BEEBEEP_OGG_VERSION)
beebeep_audio_libs_pc_version(webrtc-audio-processing-2 BEEBEEP_WEBRTC_APM_VERSION)
# "20240722.0": the LTS release and its patch level, as abseil names its tags.
set(BEEBEEP_ABSEIL_VERSION "")
set(beebeep_abseil_config "${BEEBEEP_AUDIO_LIBS_DIR}/include/absl/base/config.h")
if(EXISTS "${beebeep_abseil_config}")
  file(STRINGS "${beebeep_abseil_config}" beebeep_abseil_release REGEX "^#define ABSL_LTS_RELEASE_VERSION [0-9]+")
  file(STRINGS "${beebeep_abseil_config}" beebeep_abseil_patch REGEX "^#define ABSL_LTS_RELEASE_PATCH_LEVEL [0-9]+")
  if(beebeep_abseil_release MATCHES "([0-9]+)$")
    set(BEEBEEP_ABSEIL_VERSION "${CMAKE_MATCH_1}")
    if(beebeep_abseil_patch MATCHES "([0-9]+)$")
      string(APPEND BEEBEEP_ABSEIL_VERSION ".${CMAKE_MATCH_1}")
    endif()
  endif()
endif()

message(STATUS "Audio libraries: ${BEEBEEP_AUDIO_LIBS_DIR} (opus ${BEEBEEP_OPUS_VERSION}, ogg ${BEEBEEP_OGG_VERSION}, "
  "webrtc-audio-processing ${BEEBEEP_WEBRTC_APM_VERSION}, abseil ${BEEBEEP_ABSEIL_VERSION})")
find_package(Threads REQUIRED)

if(NOT TARGET BeebeepAudio::Opus)
  add_library(BeebeepAudio::Opus STATIC IMPORTED GLOBAL)
  set_target_properties(BeebeepAudio::Opus PROPERTIES
    IMPORTED_LOCATION "${BEEBEEP_OPUS_LIBRARY}"
    INTERFACE_INCLUDE_DIRECTORIES "${BEEBEEP_OPUS_INCLUDE_DIR}")
  if(UNIX)
    set_property(TARGET BeebeepAudio::Opus APPEND PROPERTY INTERFACE_LINK_LIBRARIES m)
  endif()

  add_library(BeebeepAudio::Ogg STATIC IMPORTED GLOBAL)
  set_target_properties(BeebeepAudio::Ogg PROPERTIES
    IMPORTED_LOCATION "${BEEBEEP_OGG_LIBRARY}"
    INTERFACE_INCLUDE_DIRECTORIES "${BEEBEEP_OGG_INCLUDE_DIR}")

  # abseil's headers sit beside the library's own, in the prefix's include/.
  add_library(BeebeepAudio::WebRtcApm STATIC IMPORTED GLOBAL)
  set_target_properties(BeebeepAudio::WebRtcApm PROPERTIES
    IMPORTED_LOCATION "${BEEBEEP_WEBRTC_APM_LIBRARY}"
    INTERFACE_INCLUDE_DIRECTORIES "${BEEBEEP_WEBRTC_APM_INCLUDE_DIR};${BEEBEEP_AUDIO_LIBS_DIR}/include")
  # MSVC: the Debug configuration takes the /MDd archive; any other finds no
  # IMPORTED_LOCATION_<CONFIG> of its own and falls back on IMPORTED_LOCATION,
  # the /MD one (Release, RelWithDebInfo, MinSizeRel alike).
  if(BEEBEEP_WEBRTC_APM_LIBRARY_DEBUG)
    set_property(TARGET BeebeepAudio::WebRtcApm APPEND PROPERTY IMPORTED_CONFIGURATIONS DEBUG)
    set_target_properties(BeebeepAudio::WebRtcApm PROPERTIES
      IMPORTED_LOCATION_DEBUG "${BEEBEEP_WEBRTC_APM_LIBRARY_DEBUG}")
  endif()
  if(WIN32)
    # winmm: webrtc's own os_deps on Windows (its .pc's -lwinmm); advapi32,
    # dbghelp and uuid come by #pragma comment(lib) inside the archive.
    set_property(TARGET BeebeepAudio::WebRtcApm APPEND PROPERTY INTERFACE_COMPILE_DEFINITIONS WEBRTC_WIN NOMINMAX)
    set_property(TARGET BeebeepAudio::WebRtcApm APPEND PROPERTY INTERFACE_LINK_LIBRARIES winmm)
  else()
    set_property(TARGET BeebeepAudio::WebRtcApm APPEND PROPERTY INTERFACE_COMPILE_DEFINITIONS WEBRTC_POSIX)
  endif()
  set_property(TARGET BeebeepAudio::WebRtcApm APPEND PROPERTY INTERFACE_LINK_LIBRARIES Threads::Threads)
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set_property(TARGET BeebeepAudio::WebRtcApm APPEND PROPERTY INTERFACE_LINK_LIBRARIES rt)
  endif()
  # Android: webrtc logs through the system's liblog (its .pc's -llog).
  if(ANDROID)
    set_property(TARGET BeebeepAudio::WebRtcApm APPEND PROPERTY INTERFACE_LINK_LIBRARIES log)
  endif()
  # **Their symbols stay inside whatever links them** (ELF: Linux, Android):
  # a static archive's global symbols are exported from a shared library by
  # default, and the call plugin would offer webrtc's and abseil's (about
  # 3900) to every other library of the process. Each archive by name, never
  # ALL: what else is linked statically (core's JNI entry points on Android)
  # keeps its visibility. Mach-O has no such option (macOS, still to build).
  if(UNIX AND NOT APPLE)
    foreach(beebeep_audio_target IN ITEMS Opus Ogg WebRtcApm)
      get_target_property(beebeep_audio_archive BeebeepAudio::${beebeep_audio_target} IMPORTED_LOCATION)
      get_filename_component(beebeep_audio_archive "${beebeep_audio_archive}" NAME)
      set_property(TARGET BeebeepAudio::${beebeep_audio_target} APPEND PROPERTY
        INTERFACE_LINK_OPTIONS "LINKER:--exclude-libs,${beebeep_audio_archive}")
    endforeach()
  endif()
endif()
