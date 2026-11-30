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
# The compiler's warnings for BeeBEEP's own targets: -Wall -Wextra on GCC
# and Clang, /W4 on MSVC, and the build stays at zero warnings -- a warning
# is fixed when it appears, never silenced. Applied target by target
# (beebeep_target_warnings()), never as a global flag, so fetched
# third-party code (qtkeychain) keeps its own level and does not flood the
# log. Qt's headers stay quiet at any level: CMake includes an imported
# target's headers as system/external ones (-isystem, /external:I with
# /external:W0). Warnings are not errors: the build's log is read instead.
#
# **Deliberately without -Wmissing-field-initializers**: the aggregates that
# name only some fields (the console's command table, the gossip entries)
# leave the rest at their member defaults on purpose; the warning would say
# that a thousand times and mean nothing.
#
# **Deliberately /wd4702 on the QML cache's generated sources, and only
# there** (beebeep_qmlcache_warnings()): qmlcachegen's C++ inlines Qt's
# QJSEngine/QVariant templates, and MSVC reports unreachable code in them
# while generating code -- after /external:W0 has been applied, so the
# header rule cannot stop it. Those files are Qt's code compiled in our
# target; C4702 stays on for every file of ours.
#
# ######################################################################

function(beebeep_target_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE $<$<COMPILE_LANGUAGE:C,CXX>:/W4>)
    return()
  endif()
  target_compile_options(${target} PRIVATE
    $<$<COMPILE_LANGUAGE:CXX,OBJCXX>:-Wall -Wextra -Wno-missing-field-initializers>
  )
endfunction()

# Called once qt_add_qml_module() has added the target's QML files: their
# compiled C++ is in the target's sources, under .rcc/qmlcache/.
function(beebeep_qmlcache_warnings target)
  if(NOT MSVC)
    return()
  endif()
  get_target_property(qmlcache_sources ${target} SOURCES)
  list(FILTER qmlcache_sources INCLUDE REGEX "/\\.rcc/qmlcache/[^/]+\\.cpp$")
  if(NOT qmlcache_sources)
    message(WARNING "${target} has no QML cache sources: Qt's C4702 is not kept out of its build")
    return()
  endif()
  set_property(SOURCE ${qmlcache_sources} APPEND PROPERTY COMPILE_OPTIONS /wd4702)
endfunction()
