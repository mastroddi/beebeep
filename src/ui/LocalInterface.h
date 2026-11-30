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


#ifndef MM_LOCALINTERFACE_H
#define MM_LOCALINTERFACE_H

#include <QHostAddress>
#include <QList>
#include <QNetworkInterface>
#include <QString>

/**
 * @struct LocalInterface
 * @brief One of this machine's network interfaces as an address choice reads it: its name, flags, Qt type and addresses.
 *
 * **Deliberately facts, not a QNetworkInterface**: a QNetworkInterface
 * cannot be made up, so a choice that takes these can be tested with any
 * list -- a VPN's `tun0` first, a Wi-Fi after it -- on any machine.
 */
struct LocalInterface
{
  QString name;
  QNetworkInterface::InterfaceFlags flags;
  QNetworkInterface::InterfaceType type = QNetworkInterface::Unknown;
  QList<QHostAddress> addresses;

  /** @brief This machine's interfaces, in the system's order. */
  [[nodiscard]] static QList<LocalInterface> fromSystem()
  {
    QList<LocalInterface> interfaces;
    for( const QNetworkInterface& network_interface : QNetworkInterface::allInterfaces() )
    {
      LocalInterface local { network_interface.name(), network_interface.flags(), network_interface.type(), {} };
      for( const QNetworkAddressEntry& entry : network_interface.addressEntries() )
        local.addresses.append( entry.ip() );
      interfaces.append( local );
    }
    return interfaces;
  }
};

#endif // MM_LOCALINTERFACE_H
