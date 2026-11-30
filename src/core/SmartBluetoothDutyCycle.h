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

#ifndef MM_SMARTBLUETOOTHDUTYCYCLE_H
#define MM_SMARTBLUETOOTHDUTYCYCLE_H

#include "MeshConfig.h"

#include <QtGlobal>

/**
 * @class SmartBluetoothDutyCycle
 * @brief Chooses how the always-on Bluetooth scan alternates between listening and resting, from what is going on around it.
 *
 * The scan is the expensive half of Bluetooth (and on a chip shared with
 * Wi-Fi it delays the Wi-Fi), and its cycle is also how fast a new
 * neighbour is noticed. So it runs without rest while noticing matters
 * most -- a search the user pressed, few links up, traffic a moment ago --
 * and otherwise listens bluetoothScanOnMsecs out of every on + off.
 * Saving power, it keeps bluetoothScanPowerSavePercent of that time: the
 * listening window stays as long (a shorter one would hear nothing) and
 * the rest grows. A search the user pressed is never shortened.
 *
 * **Deliberately no charging fact**: no probe on any platform reports it
 * yet; a phone on a charger is cycled as one on its battery.
 *
 * **Pure**: the caller passes the facts and asks again when one changes
 * or the current window ends.
 */
class SmartBluetoothDutyCycle
{
public:
  /** @brief What the cycle is chosen from. **Deliberately bare camelCase fields**: a plain data holder. */
  struct Facts
  {
    bool isSearching{ false };     /**< A search the user pressed is running. */
    int linksUp{ 0 };              /**< GATT links open now, of every kind. */
    qint64 msecsSinceTraffic{ -1 }; /**< Since a link last carried something; -1 never. */
    bool isPowerSaving{ false };   /**< The system's power saving is on. */
  };

  /** @brief One cycle: listen onMsecs, then rest offMsecs; offMsecs 0 is a scan without rest. */
  struct Cycle
  {
    int onMsecs{ 0 };
    int offMsecs{ 0 };
    [[nodiscard]] bool isContinuous() const noexcept { return offMsecs == 0; }
    [[nodiscard]] bool operator==( const Cycle& other ) const noexcept = default;
  };

  /** @brief The cycle for facts, with config's numbers. */
  [[nodiscard]] static Cycle choose( const Facts& facts, const MeshConfig& config ) noexcept;
};

#endif // MM_SMARTBLUETOOTHDUTYCYCLE_H
