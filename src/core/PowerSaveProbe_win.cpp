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

#include "PowerSaveProbe.h"

#include <qt_windows.h>

bool PowerSaveProbe::isPowerSaving()
{
  // SystemStatusFlag is 1 while Battery Saver (Energy Saver on Windows 11)
  // is on. Only 0 has been seen so far, on a VM with no battery.
  SYSTEM_POWER_STATUS power_status = {};
  if( !::GetSystemPowerStatus( &power_status ) )
    return false;
  return power_status.SystemStatusFlag == 1;
}
