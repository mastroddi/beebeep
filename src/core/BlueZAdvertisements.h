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

#ifndef MM_BLUEZADVERTISEMENTS_H
#define MM_BLUEZADVERTISEMENTS_H

#include <QStringList>

/**
 * @class BlueZAdvertisements
 * @brief This process' Bluetooth advertisements as BlueZ has them, to take down one that Qt forgot.
 *
 * QLowEnergyController::stopAdvertising() does nothing while BlueZ has not
 * yet answered the start (40 to 140 ms on a quiet machine): Qt drops its
 * side, BlueZ then puts the advertisement on the air, and it stays there
 * until this process ends. So BluetoothAdvertiser reads its names before it
 * stops and asks BlueZ itself afterwards. The order is the connection's, the
 * same one Qt uses: what is asked here always comes after the start. One Qt
 * took down already is unknown to BlueZ by then, and nothing happens.
 *
 * Anywhere but Linux there is nothing to read and nothing to take down.
 */
class BlueZAdvertisements
{
public:
  /** @brief The D-Bus paths of the advertisements Qt has in this process now, answered by BlueZ or not. */
  [[nodiscard]] static QStringList current();

  /** @brief Asks BlueZ to take paths off the air, on every adapter; the answer is not waited for. */
  static void takeDown( const QStringList& paths );

  /** @brief The full paths of the objects right under path, from its introspection's XML; none from anything else. */
  [[nodiscard]] static QStringList childrenOf( const QString& path, const QString& introspection );
};

#endif // MM_BLUEZADVERTISEMENTS_H
