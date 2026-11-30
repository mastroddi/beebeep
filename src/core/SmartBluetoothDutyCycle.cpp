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

#include "SmartBluetoothDutyCycle.h"

#include <algorithm>
#include <limits>

SmartBluetoothDutyCycle::Cycle SmartBluetoothDutyCycle::choose( const Facts& facts, const MeshConfig& config ) noexcept
{
  const int on_msecs = std::max( 1, config.bluetoothScanOnMsecs );
  if( facts.isSearching )
    return { on_msecs, 0 };

  const bool is_busy = facts.linksUp <= config.bluetoothScanBusyLinks ||
                       ( facts.msecsSinceTraffic >= 0 && facts.msecsSinceTraffic < qint64( config.bluetoothScanTrafficSecs ) * 1000 );
  Cycle cycle{ on_msecs, is_busy ? 0 : std::max( 0, config.bluetoothScanOffMsecs ) };

  const int percent = std::clamp( config.bluetoothScanPowerSavePercent, 1, 100 );
  if( !facts.isPowerSaving || percent == 100 )
    return cycle;

  // The share listened, on / ( on + off ), times percent: the window kept,
  // the whole period stretched.
  const qint64 period_msecs = ( qint64( cycle.onMsecs ) + cycle.offMsecs ) * 100 / percent;
  cycle.offMsecs = static_cast<int>( std::min<qint64>( period_msecs - cycle.onMsecs, std::numeric_limits<int>::max() ) );
  return cycle;
}
