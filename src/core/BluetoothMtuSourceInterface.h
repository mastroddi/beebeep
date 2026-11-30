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

#ifndef MM_BLUETOOTHMTUSOURCEINTERFACE_H
#define MM_BLUETOOTHMTUSOURCEINTERFACE_H

#include <QString>

#include <functional>

class QObject;

/**
 * @class BluetoothMtuSourceInterface
 * @brief Where a central learns its link's ATT MTU when Qt does not say it: the platform's own record of the exchange.
 *
 * **Deliberately asked, never relied on**: Qt's controller reports the MTU
 * where the platform gives it to Qt; where it does not (Qt's BlueZ D-Bus
 * central reports -1 for every link), this asks the platform directly. An
 * answer of -1 leaves the link at the default, as before.
 */
class BluetoothMtuSourceInterface
{
public:
  virtual ~BluetoothMtuSourceInterface() = default;

  /**
   * @brief Asks for the ATT MTU of the link this side holds as central to the device at device_key; done is called later, never inside this call.
   * @param device_key BluetoothDiscoverer::deviceKey() of the peripheral.
   * @param context done is dropped when context is destroyed before the answer.
   * @param done Called once with the MTU, or -1 when the platform does not say.
   */
  virtual void requestMtu( const QString& device_key, QObject* context, std::function<void( int )> done ) = 0;
};

#endif // MM_BLUETOOTHMTUSOURCEINTERFACE_H
