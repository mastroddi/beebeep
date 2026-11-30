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

#ifndef MM_LEASECLAIM_H
#define MM_LEASECLAIM_H

#include "NetworkAddress.h"

#include <QByteArray>
#include <QString>

/**
 * @struct LeaseClaim
 * @brief One way a peer is believed reachable, and until when -- a row of ReachabilityLeaseTable.
 *
 * **Deliberately bare camelCase fields**: a plain data holder.
 */
struct LeaseClaim
{
  /** @brief Where the claim comes from. **Local-only, never serialized**: no explicit values. */
  enum class Source
  {
    Broadcast,  /**< An Announce heard first-hand on one of our interfaces; expires at now + T. */
    Connection, /**< A live link (native TCP or Bluetooth): no expiry, it lives exactly as long as the link. A successful dial is one of these. */
    Nearby,     /**< A contact recognised one Bluetooth hop away by their beacon id: a hint, never a proof; expires at the last sighting + bluetoothNearbyLeaseSecs. */
    Mesh        /**< A contact's presence flooded over the Bluetooth mesh: a hint, never a proof; expires with the presence's validity, at most meshPresenceValidityMaxSecs. */
  };

  Source source{ Source::Broadcast };
  NetworkAddress address;      /**< Where the peer listens: the datagram's source host and the port it announced, or the link's remote address (empty for Bluetooth). */
  int interfaceIndex{ 0 };     /**< Broadcast: our interface it was heard on. */
  quint64 linkId{ 0 };         /**< Connection: the link. */
  qint64 expiresAtMsecs{ -1 }; /**< Broadcast, Nearby: on Core's monotonic clock. Connection: -1, never. */
  int stretchPercent{ 100 };   /**< Broadcast: what its validity was stretched by -- 100 on a wire, leaseWirelessStretchPercent off one. */
  QByteArray beaconKey;        /**< Nearby: the beacon id it was last heard by, or the device key of a device that puts none on the air (BluetoothBeaconMap::keyOf()). */
  int rssi{ 0 };               /**< Nearby: the signal it was last heard with, dBm. */
  int meshHops{ 0 };           /**< Mesh: how many hops the last presence came over, 1 for a neighbour. */

  /** @brief A stable English name for source, for the console ("Broadcast", "Connection", "Nearby", "Mesh"). */
  [[nodiscard]] static QString sourceName( Source source );
};

#endif // MM_LEASECLAIM_H
