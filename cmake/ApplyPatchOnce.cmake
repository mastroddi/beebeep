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
# Applies one patch file to the current directory (a FetchContent source
# tree), idempotently: FetchContent re-runs its PATCH_COMMAND on a later
# configure of an already-populated tree, and a plain `git apply` then stops
# with "patch does not apply". A patch that already applies in reverse is
# taken as applied and skipped; anything else that does not apply is still a
# hard error, never silently ignored.
#
# Usage: cmake [-DGIT_EXECUTABLE=<git path>] -DPATCH_FILE=<absolute path> -P ApplyPatchOnce.cmake

if(NOT PATCH_FILE)
  message(FATAL_ERROR "ApplyPatchOnce: PATCH_FILE not set")
endif()
if(NOT GIT_EXECUTABLE)
  set(GIT_EXECUTABLE git)
endif()

execute_process(
  COMMAND "${GIT_EXECUTABLE}" apply --ignore-whitespace --reverse --check "${PATCH_FILE}"
  RESULT_VARIABLE already_applied
  OUTPUT_QUIET ERROR_QUIET
)
if(already_applied EQUAL 0)
  message(STATUS "ApplyPatchOnce: already applied, skipping ${PATCH_FILE}")
  return()
endif()

execute_process(
  COMMAND "${GIT_EXECUTABLE}" apply --ignore-whitespace "${PATCH_FILE}"
  RESULT_VARIABLE apply_result
)
if(NOT apply_result EQUAL 0)
  message(FATAL_ERROR "ApplyPatchOnce: ${PATCH_FILE} does not apply")
endif()
message(STATUS "ApplyPatchOnce: applied ${PATCH_FILE}")
