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
# The oldest macOS a build runs on: 14.4, Qt 6.12's own minimum
# (QT_SUPPORTED_MIN_MACOS_VERSION) and the LSMinimumSystemVersion of
# assets/macos/Info.plist. Included before the first project() -- by
# code/CMakeLists.txt and by whatever adds it --, since the deployment
# target takes part in the compiler's configuration there.
#
# **Never left empty on a Mac**: CMake then passes no -mmacosx-version-min
# and clang takes the SDK's own version, so a build made with the macOS 26
# SDK refused to start on macOS 15 while its Info.plist said 14.4.
#
# **Only for a build without a toolchain file**: before project() the
# platform is not known yet, and every toolchain says its own -- Qt's
# (qt-cmake) 14.4 for macOS and 18 for iOS, the NDK's for Android. A value
# given on the command line, kept in the cache or in MACOSX_DEPLOYMENT_TARGET
# is never replaced.
#
# ######################################################################

if(CMAKE_HOST_APPLE AND NOT CMAKE_TOOLCHAIN_FILE AND NOT CMAKE_OSX_DEPLOYMENT_TARGET
    AND NOT DEFINED ENV{MACOSX_DEPLOYMENT_TARGET})
  # FORCE: a cache made before this file holds the variable, empty.
  set(CMAKE_OSX_DEPLOYMENT_TARGET "14.4" CACHE STRING "The oldest macOS this build runs on" FORCE)
endif()
