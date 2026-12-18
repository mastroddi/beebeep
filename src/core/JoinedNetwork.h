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

#ifndef MM_JOINEDNETWORK_H
#define MM_JOINEDNETWORK_H

#include "NetworkCategory.h"

#include <QList>
#include <QMetaType>
#include <QNetworkAddressEntry>
#include <QNetworkInterface>
#include <QString>

/**
 * @struct JoinedNetwork
 * @brief One network this machine is on right now, through one local interface, as a LocalNetworkProbeInterface reports it.
 *
 * Plain data holder. A machine on Ethernet and Wi-Fi at once reports
 * two; a peer belongs to the one whose addressEntries contain its
 * address (LocalNetworks::networkIdForAddress()).
 */
struct JoinedNetwork
{
  QString networkId;                          /**< Stable fingerprint (see NetworkFingerprint); empty while the network cannot be identified yet, which counts as public. */
  QString name;                               /**< Human-readable label for the UI: the Windows network name, or the interface and its subnet. */
  int interfaceIndex = 0;                     /**< QNetworkInterface::index() of the local interface this network is reached through. */
  QNetworkInterface::InterfaceType interfaceType = QNetworkInterface::Unknown; /**< That interface's kind: the interface names a network by it (Wi-Fi, a cable). */
  QList<QNetworkAddressEntry> addressEntries; /**< The local interface's own addresses and prefixes -- what a peer address is matched against. */
  NetworkCategory systemCategory = NetworkCategory::Unclassified; /**< The operating system's own classification (Windows); Unclassified where the OS has none; read by the firewall watcher and told in the support file. */

  bool operator==( const JoinedNetwork& ) const = default;
};

// Crosses from Core's thread to the network thread inside a queued signal
// (Core::joinedNetworksChanged()).
Q_DECLARE_METATYPE( JoinedNetwork )

#endif // MM_JOINEDNETWORK_H
