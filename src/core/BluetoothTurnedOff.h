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


#ifndef MM_BLUETOOTHTURNEDOFF_H
#define MM_BLUETOOTHTURNEDOFF_H

#include <QString>
#include <QtGlobal>

/**
 * @class BluetoothTurnedOff
 * @brief The one place that says whether this BeeBEEP leaves Bluetooth alone: for now, on Windows.
 *
 * Asked once at the start (CoreBootstrap) and told to Core before anything
 * of Bluetooth is made. Turned off, no thread, manager, advertiser, scanner
 * or adapter watch exists: the system's Bluetooth is never asked anything,
 * and the interface says so beside each option instead of offering it.
 *
 * **Deliberately a decision taken while running, never an \#ifdef at each
 * use**: both answers are tried on any system. Bluetooth comes back on
 * Windows by changing byPlatform() alone.
 */
class BluetoothTurnedOff
{
public:
  BluetoothTurnedOff() = delete;

  /** @brief True on a Windows build: the one thing to change the day Bluetooth works there. */
  [[nodiscard]] static constexpr bool byPlatform() noexcept
  {
#if defined( Q_OS_WIN )
    return true;
#else
    return false;
#endif
  }

  /**
   * @brief Whether Bluetooth is turned off for this start.
   * @param option `--bluetooth`'s word, "on" or "off"; anything else leaves it to the platform.
   * @param by_platform byPlatform(); a parameter so that both platforms are tested on any machine.
   */
  [[nodiscard]] static bool forThisStart( const QString& option, bool by_platform = byPlatform() )
  {
    if( option == QLatin1String( "on" ) )
      return false;
    return option == QLatin1String( "off" ) || by_platform;
  }
};

#endif // MM_BLUETOOTHTURNEDOFF_H
