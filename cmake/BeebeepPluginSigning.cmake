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

# Signing a plugin's library after every build, on every desktop, when the
# signing key is on this machine: so that a beebeep run from the build
# directory loads its own plugins, signed as a package's are. Without the
# key the library stays unsigned and only [Plugins] AllowUnsigned=true in
# the rc file loads it (a development rc, never a release's).
#
# The key: BEEBEEP_PLUGIN_SIGNING_KEY (a cache path), else the variable of
# the same name in the environment, else <home>/.config/beebeep/plugin-signing-key.pem
# -- sdk/sign_plugin.sh's default. **A cached path that does not exist
# falls back to the other two**: a build directory first configured with
# no home (an empty HOME) keeps a dead path in its cache for ever otherwise.
#
# Unix signs through sdk/sign_plugin.sh; Windows calls OpenSSL 3's
# openssl.exe the same way, `pkeyutl -sign -rawin` (Ed25519 over the
# library's bytes), as scripts/deploy_windows.ps1 signs a package's copy.

set(BEEBEEP_PLUGIN_SIGNING_KEY "${BEEBEEP_USER_HOME}/.config/beebeep/plugin-signing-key.pem" CACHE FILEPATH
  "The Ed25519 private key plugin libraries are signed with after each build, when the file exists")

set(BEEBEEP_PLUGIN_SIGNING_KEY_IN_USE "")
foreach(candidate "${BEEBEEP_PLUGIN_SIGNING_KEY}" "$ENV{BEEBEEP_PLUGIN_SIGNING_KEY}" "${BEEBEEP_USER_HOME}/.config/beebeep/plugin-signing-key.pem")
  if(NOT candidate STREQUAL "" AND EXISTS "${candidate}")
    set(BEEBEEP_PLUGIN_SIGNING_KEY_IN_USE "${candidate}")
    break()
  endif()
endforeach()

if(WIN32)
  find_program(BEEBEEP_PLUGIN_SIGNING_OPENSSL openssl
    HINTS "$ENV{ProgramFiles}/OpenSSL-Win64/bin" "C:/Program Files/OpenSSL-Win64/bin"
    DOC "OpenSSL 3's openssl.exe, which signs the plugins after each build on Windows")
endif()

if(BEEBEEP_PLUGIN_SIGNING_KEY_IN_USE STREQUAL "")
  message(STATUS "No plugin signing key (BEEBEEP_PLUGIN_SIGNING_KEY, ~/.config/beebeep/plugin-signing-key.pem): the plugins are built unsigned")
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
