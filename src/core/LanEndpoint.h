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
#ifndef MM_LANENDPOINT_H
#define MM_LANENDPOINT_H

#include <QHostAddress>
#include <QMetaType>
#include <QString>

/**
 * @struct LanEndpoint
 * @brief One address a node listens on in a local network: the address, its prefix, the TCP port and the network's fingerprint.
 *
 * What LanEndpointsPayload carries over a Bluetooth link, so that two peers
 * linked there try each other's address on a Wi-Fi they share where the
 * broadcast does not reach. Plain data holder.
 */
struct LanEndpoint
{
  QHostAddress address;  /**< The node's own address on that network, without a scope. */
  int prefixLength{ -1 }; /**< The prefix of that address's subnet: 24 for a /24. */
  quint16 port{ 0 };     /**< The TCP port the node accepts BeeBEEP links on. */
  QString networkId;     /**< That network's fingerprint as earlier builds told it; written empty since, the subnet deciding "same network". */

  bool operator==( const LanEndpoint& ) const = default;
};

Q_DECLARE_METATYPE( LanEndpoint )

#endif // MM_LANENDPOINT_H
