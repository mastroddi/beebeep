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
# Regenerates Version.h from src/Version.h.in on every build, stamping the
# git commit count as BEEBEEP_BUILD_NUMBER -- the closest git equivalent to
# a Subversion-style per-checkout revision number: git has no monotonic
# per-file revision, but `git rev-list --count HEAD` is monotonic per
# commit on the branch actually being built, which is exactly what a
# "build number" needs to be.
#
# Invoked via `cmake -P` from an always-run custom target (see
# CMakeLists.txt), never at plain configure time, so the build number
# stays accurate across incremental builds without a full reconfigure.
#
# Git is asked from SOURCE_DIR itself -- does it track CMakeLists.txt
# there? -- never by looking for a .git beside it: the source folder may be
# a subfolder of a larger checkout, or a git worktree whose .git is a file.
# When git tracks these sources it is believed: ARCHIVE_COMMIT.txt holds
# only git's unexpanded placeholders there. An archive unpacked inside some
# other repository is no tracked source, so it keeps its own identity.
#
# **The build number stamp**: when SOURCE_DIR holds BUILD_NUMBER.txt, its
# one `build_number=<digits>` line is the build number and wins over
# `git rev-list --count HEAD`. A tree published with a history of its own
# carries it, so that its builds show the same number as the tree it was
# exported from; the commit hash, its date and the dirty flag still come
# from the git holding the source, where anyone can check them. A stamp
# present but malformed stops the build: a release must never ship with a
# silently wrong number. The source tree of a development checkout never
# holds the file.
#
# Without git, the commit hash and its epoch come from ARCHIVE_COMMIT.txt,
# which `git archive` fills in (export-subst, .gitattributes) with the
# public commit the source archive was made from: its commit= and
# commit_epoch= lines, each one still a placeholder -- or missing -- keeping
# its no-git value ("unknown", the configure time). The build number then
# comes from BUILD_NUMBER.txt alone.
#
# ######################################################################

if(NOT DEFINED SRC_TEMPLATE OR NOT DEFINED DST_HEADER OR NOT DEFINED SOURCE_DIR)
  message(FATAL_ERROR "GenerateVersionInfo.cmake requires SRC_TEMPLATE, DST_HEADER and SOURCE_DIR")
endif()

set(BEEBEEP_BUILD_NUMBER "0")
set(BEEBEEP_GIT_COMMIT "unknown")
set(BEEBEEP_GIT_DIRTY "0")

# The one floor a running binary can be certain of: it cannot have started
# before its own code was committed. HEAD's commit date, not __DATE__ (local
# time with no zone, and only as fresh as that one file's last recompilation)
# and not the build machine's clock (the same commit must give the same
# binary). Outside a git checkout, a source archive's ARCHIVE_COMMIT.txt gives
# the same commit date (commit_epoch=); only a bare tree falls to
# string(TIMESTAMP) -- which honours SOURCE_DATE_EPOCH, so a reproducible
# build still gets a real, agreed value; 0 means no certain floor at all.
set(BEEBEEP_BUILD_EPOCH_SECS "0")

# The stamp first, so a malformed one stops the build whatever else is here.
set(_stamped_build_number "")
if(EXISTS "${SOURCE_DIR}/BUILD_NUMBER.txt")
  file(STRINGS "${SOURCE_DIR}/BUILD_NUMBER.txt" _stamp_lines REGEX "^build_number=")
  list(LENGTH _stamp_lines _stamp_line_count)
  if(NOT _stamp_line_count EQUAL 1 OR NOT _stamp_lines MATCHES "^build_number=[1-9][0-9]*$")
    message(FATAL_ERROR "GenerateVersionInfo: ${SOURCE_DIR}/BUILD_NUMBER.txt must hold exactly one build_number=<digits> line, got \"${_stamp_lines}\"")
  endif()
  string(REGEX REPLACE "^build_number=" "" _stamped_build_number "${_stamp_lines}")
endif()

find_package(Git QUIET)

# The git holding SOURCE_DIR counts only when it tracks these sources: an
# archive unpacked inside some other repository keeps its own stamp.
set(_inside_git FALSE)
if(GIT_EXECUTABLE)
  execute_process(
    COMMAND ${GIT_EXECUTABLE} ls-files --error-unmatch -- CMakeLists.txt
    WORKING_DIRECTORY ${SOURCE_DIR}
    RESULT_VARIABLE _tracked_result
    OUTPUT_QUIET
    ERROR_QUIET
  )
  if(_tracked_result EQUAL 0)
    set(_inside_git TRUE)
  endif()
endif()

if(_inside_git)
  execute_process(
    COMMAND ${GIT_EXECUTABLE} rev-list --count HEAD
    WORKING_DIRECTORY ${SOURCE_DIR}
    OUTPUT_VARIABLE _rev_count
    OUTPUT_STRIP_TRAILING_WHITESPACE
    RESULT_VARIABLE _rev_count_result
    ERROR_QUIET
  )
  if(_rev_count_result EQUAL 0 AND _rev_count)
    set(BEEBEEP_BUILD_NUMBER "${_rev_count}")
  endif()

  execute_process(
    COMMAND ${GIT_EXECUTABLE} rev-parse HEAD
    WORKING_DIRECTORY ${SOURCE_DIR}
    OUTPUT_VARIABLE _commit
    OUTPUT_STRIP_TRAILING_WHITESPACE
    RESULT_VARIABLE _commit_result
    ERROR_QUIET
  )
  if(_commit_result EQUAL 0 AND _commit)
    set(BEEBEEP_GIT_COMMIT "${_commit}")
  endif()

  execute_process(
    COMMAND ${GIT_EXECUTABLE} log -1 --format=%ct
    WORKING_DIRECTORY ${SOURCE_DIR}
    OUTPUT_VARIABLE _commit_epoch
    OUTPUT_STRIP_TRAILING_WHITESPACE
    RESULT_VARIABLE _commit_epoch_result
    ERROR_QUIET
  )
  if(_commit_epoch_result EQUAL 0 AND _commit_epoch MATCHES "^[0-9]+$")
    set(BEEBEEP_BUILD_EPOCH_SECS "${_commit_epoch}")
  endif()

  # **Deliberately not every file**: the pathspec comes from
  # DirtyCheckPathspec.txt beside this script, the one the deploy scripts'
  # refusal reads too; it leaves out the .qm lrelease rewrites in place
  # while this runs, which made a fresh build of a clean tree "+dirty".
  file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/DirtyCheckPathspec.txt" _dirty_pathspec REGEX "^[^#]")
  list(TRANSFORM _dirty_pathspec STRIP)
  list(FILTER _dirty_pathspec EXCLUDE REGEX "^$")
  execute_process(
    COMMAND ${GIT_EXECUTABLE} status --porcelain -- ${_dirty_pathspec}
    WORKING_DIRECTORY ${SOURCE_DIR}
    OUTPUT_VARIABLE _dirty_status
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
  )
  if(_dirty_status)
    set(BEEBEEP_GIT_DIRTY "1")
  endif()
elseif(EXISTS "${SOURCE_DIR}/ARCHIVE_COMMIT.txt")
  # key|the variable it fills|the pattern of a value git archive wrote. A
  # placeholder left as is ($Format:...$: not made by git archive) or a
  # missing line keeps that variable's no-git value.
  set(_archive_said FALSE)
  foreach(_stamp IN ITEMS "commit|BEEBEEP_GIT_COMMIT|[0-9a-f]+"
                          "commit_epoch|BEEBEEP_BUILD_EPOCH_SECS|[0-9]+")
    string(REPLACE "|" ";" _stamp "${_stamp}")
    list(GET _stamp 0 _key)
    list(GET _stamp 1 _variable)
    list(GET _stamp 2 _pattern)
    file(STRINGS "${SOURCE_DIR}/ARCHIVE_COMMIT.txt" _line REGEX "^${_key}=${_pattern}$")
    if(_line)
      string(REGEX REPLACE "^${_key}=" "" ${_variable} "${_line}")
      set(_archive_said TRUE)
    endif()
  endforeach()
  set(_epoch_said "${BEEBEEP_BUILD_EPOCH_SECS}")
  if(_epoch_said STREQUAL "0")
    set(_epoch_said "the configure time")
  endif()
  if(_archive_said)
    message(STATUS "GenerateVersionInfo: from the source archive's ARCHIVE_COMMIT.txt: commit ${BEEBEEP_GIT_COMMIT}, build epoch ${_epoch_said}")
  else()
    message(STATUS "GenerateVersionInfo: no git tracking these sources and ARCHIVE_COMMIT.txt not filled by git archive -- the commit unknown")
  endif()
elseif(_stamped_build_number)
  message(STATUS "GenerateVersionInfo: no git tracking these sources and no ARCHIVE_COMMIT.txt -- the build number from BUILD_NUMBER.txt, the commit unknown")
elseif(NOT GIT_EXECUTABLE)
  message(WARNING "GenerateVersionInfo: git was not found on this machine (not on PATH?) -- BEEBEEP_BUILD_NUMBER stays 0. Install git, or add it to PATH, to get a real build number.")
else()
  message(STATUS "GenerateVersionInfo: no git tracking these sources and no ARCHIVE_COMMIT.txt -- BEEBEEP_BUILD_NUMBER stays 0 (a bare export with no stamp)")
endif()

if(_stamped_build_number)
  set(BEEBEEP_BUILD_NUMBER "${_stamped_build_number}")
endif()

if(BEEBEEP_BUILD_EPOCH_SECS STREQUAL "0")
  # No git and no stamp here: this build's own configure time, which
  # honours SOURCE_DATE_EPOCH, is still a far better floor than nothing.
  string(TIMESTAMP BEEBEEP_BUILD_EPOCH_SECS "%s" UTC)
endif()

configure_file("${SRC_TEMPLATE}" "${DST_HEADER}.tmp" @ONLY)

# Only replace the real header if its content actually changed, so a
# rebuild with no new commits does not needlessly force a recompile of
# every file that includes Version.h.
if(EXISTS "${DST_HEADER}")
  execute_process(
    COMMAND ${CMAKE_COMMAND} -E compare_files "${DST_HEADER}.tmp" "${DST_HEADER}"
    RESULT_VARIABLE _files_differ
  )
else()
  set(_files_differ 1)
endif()

if(_files_differ)
  # file(REMOVE) first, rather than relying on file(RENAME) to overwrite an
  # existing destination on its own: portable across every CMake version,
  # not just the ones where RENAME is documented to replace unconditionally.
  file(REMOVE "${DST_HEADER}")
  file(RENAME "${DST_HEADER}.tmp" "${DST_HEADER}")
else()
  file(REMOVE "${DST_HEADER}.tmp")
endif()
