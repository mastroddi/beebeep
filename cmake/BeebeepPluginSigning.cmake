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

# Signing a plugin's library after every build, with a key somebody names
# for that build. Without one the library stays unsigned and only [Plugins]
# AllowUnsigned=true in the rc file loads it (a development rc, never a
# release's).
#
# The key: BEEBEEP_PLUGIN_SIGNING_KEY, a cache path, else the variable of the
# same name in the environment. **Never BeeBEEP's own key at its usual place**
# (<home>/.config/beebeep/plugin-signing-key.pem), named or not: a trial build
# signed by it is a plugin every BeeBEEP in the world accepts. The packaging
# scripts take that key by themselves and sign the copy they package. A build
# folder made before holds that path in its cache: it is passed over.
# **A key named and not there stops the configuration**, never a fallback.
#
# Unix signs through sdk/sign_plugin.sh; Windows calls OpenSSL 3's
# openssl.exe the same way, `pkeyutl -sign -rawin` (Ed25519 over the
# library's bytes), as scripts/deploy_windows.ps1 signs a package's copy.

set(BEEBEEP_PLUGIN_SIGNING_KEY "" CACHE FILEPATH
  "An Ed25519 private key for this build's plugins alone, a throwaway one; empty leaves them unsigned")

set(BEEBEEP_PLUGIN_SIGNING_KEY_IN_USE "")
foreach(candidate "${BEEBEEP_PLUGIN_SIGNING_KEY}" "$ENV{BEEBEEP_PLUGIN_SIGNING_KEY}")
  if(candidate STREQUAL "")
    continue()
  endif()
  file(REAL_PATH "${candidate}" beebeep_key_path)
  if("${candidate};${beebeep_key_path}" MATCHES "[/\\\\]\\.config[/\\\\]beebeep[/\\\\]plugin-signing-key\\.pem(;|$)")
    message(STATUS "BeeBEEP's own plugin key is not used by a build: only the packaging scripts sign with it")
    continue()
  endif()
  if(NOT EXISTS "${candidate}")
    message(FATAL_ERROR "BEEBEEP_PLUGIN_SIGNING_KEY names a key that is not there: ${candidate}. Name an existing file")
  endif()
  set(BEEBEEP_PLUGIN_SIGNING_KEY_IN_USE "${candidate}")
  break()
endforeach()

if(WIN32)
  find_program(BEEBEEP_PLUGIN_SIGNING_OPENSSL openssl
    HINTS "$ENV{ProgramFiles}/OpenSSL-Win64/bin" "C:/Program Files/OpenSSL-Win64/bin"
    DOC "OpenSSL 3's openssl.exe, which signs the plugins after each build on Windows")
endif()

if(BEEBEEP_PLUGIN_SIGNING_KEY_IN_USE STREQUAL "")
  message(STATUS "No key named for this build (BEEBEEP_PLUGIN_SIGNING_KEY): the plugins are built unsigned")
elseif(WIN32 AND NOT BEEBEEP_PLUGIN_SIGNING_OPENSSL)
  message(STATUS "No openssl.exe to sign the plugins with: they are built unsigned")
  set(BEEBEEP_PLUGIN_SIGNING_KEY_IN_USE "")
else()
  message(STATUS "Plugins signed after each build with ${BEEBEEP_PLUGIN_SIGNING_KEY_IN_USE}")
endif()

# beebeep_sign_plugin_after_build( <target> <what> ): signs <target>'s
# library into <library>.sig after each build, when a key is in use.
function(beebeep_sign_plugin_after_build target what)
  if(BEEBEEP_PLUGIN_SIGNING_KEY_IN_USE STREQUAL "")
    return()
  endif()
  if(WIN32)
    add_custom_command(TARGET ${target} POST_BUILD
      COMMAND "${BEEBEEP_PLUGIN_SIGNING_OPENSSL}" pkeyutl -sign -inkey "${BEEBEEP_PLUGIN_SIGNING_KEY_IN_USE}" -rawin
              -in "$<TARGET_FILE:${target}>" -out "$<TARGET_FILE:${target}>.sig"
      COMMENT "Signing ${what}"
      VERBATIM
    )
  else()
    add_custom_command(TARGET ${target} POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E env "BEEBEEP_PLUGIN_SIGNING_KEY=${BEEBEEP_PLUGIN_SIGNING_KEY_IN_USE}"
              "${PROJECT_SOURCE_DIR}/sdk/sign_plugin.sh" sign "$<TARGET_FILE:${target}>"
      COMMENT "Signing ${what}"
      VERBATIM
    )
  endif()
endfunction()

# The same for one more file a plugin brings beside its library -- its .qm
# files: a translation can rewrite any text of the application, so a signed
# plugin's loads only with a valid <file>.sig. file is a path the build
# writes before target's POST_BUILD signing runs (a copy made in an earlier
# POST_BUILD command of the same target).
function(beebeep_sign_plugin_file_after_build target file what)
  if(BEEBEEP_PLUGIN_SIGNING_KEY_IN_USE STREQUAL "")
    return()
  endif()
  if(WIN32)
    add_custom_command(TARGET ${target} POST_BUILD
      COMMAND "${BEEBEEP_PLUGIN_SIGNING_OPENSSL}" pkeyutl -sign -inkey "${BEEBEEP_PLUGIN_SIGNING_KEY_IN_USE}" -rawin
              -in "${file}" -out "${file}.sig"
      COMMENT "Signing ${what}"
      VERBATIM
    )
  else()
    add_custom_command(TARGET ${target} POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E env "BEEBEEP_PLUGIN_SIGNING_KEY=${BEEBEEP_PLUGIN_SIGNING_KEY_IN_USE}"
              "${PROJECT_SOURCE_DIR}/sdk/sign_plugin.sh" sign "${file}"
      COMMENT "Signing ${what}"
      VERBATIM
    )
  endif()
endfunction()
