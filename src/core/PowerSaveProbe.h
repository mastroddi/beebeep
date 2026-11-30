//////////////////////////////////////////////////////////////////////
//
// BeeBEEP
//
// Peer-to-peer (P2P) secure messenger for mobile and desktop platforms.
//
// Copyright (C) 2010-2026 Marco Mastroddi
// SPDX-License-Identifier: GPL-3.0-only
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License version 3 as
// published by the Free Software Foundation.
//
// This program is distributed in the hope that it will be useful, but
// WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
// General Public License for more details. You should have received a
// copy of it along with this program (LICENSE); if not, see
// <https://www.gnu.org/licenses/>.
//
// Author: Marco Mastroddi <https://www.marcomastroddi.com>
//
//////////////////////////////////////////////////////////////////////

#ifndef MM_POWERSAVEPROBE_H
#define MM_POWERSAVEPROBE_H

#include "PowerSaveProbeInterface.h"

/**
 * @class PowerSaveProbe
 * @brief The real PowerSaveProbeInterface for the platform being built, one implementation file per platform, selected by CMake.
 *
 * - PowerSaveProbe_apple.mm -- macOS and iOS: `NSProcessInfo`'s
 *   `lowPowerModeEnabled` (macOS 12 or later; always false before).
 * - PowerSaveProbe_win.cpp -- Windows: `GetSystemPowerStatus()`'s
 *   `SystemStatusFlag`, Battery Saver (Energy Saver on Windows 11).
 * - PowerSaveProbe_other.cpp -- Android and Linux for now: never saving
 *   power, until their adapters exist.
 */
class PowerSaveProbe : public PowerSaveProbeInterface
{
public:
  PowerSaveProbe() = default;

  PowerSaveProbe( const PowerSaveProbe& ) = delete;
  PowerSaveProbe& operator=( const PowerSaveProbe& ) = delete;
  PowerSaveProbe( PowerSaveProbe&& ) = delete;
  PowerSaveProbe& operator=( PowerSaveProbe&& ) = delete;

  [[nodiscard]] bool isPowerSaving() override;
};

#endif // MM_POWERSAVEPROBE_H
