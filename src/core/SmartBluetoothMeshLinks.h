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

#ifndef MM_SMARTBLUETOOTHMESHLINKS_H
#define MM_SMARTBLUETOOTHMESHLINKS_H

#include "MeshConfig.h"

#include <QByteArray>

/**
 * @class SmartBluetoothMeshLinks
 * @brief Chooses which Bluetooth links carry the mesh alone, with no Message connection: which neighbour this device dials or keeps for it, and how many it holds.
 *
 * Such a link comes three ways: a read this device kept instead of hanging
 * up, a dial for the mesh to a neighbour read already, a stranger's link
 * accepted. Together they stay within bluetoothMeshLinks, so the links
 * bluetoothMaxLinks leaves always remain for a read or a contact's dial;
 * a dial for the mesh also never takes the last of bluetoothMaxLinks.
 *
 * **One link per pair, without a word exchanged**: a device dials or keeps
 * for the mesh only a neighbour whose beacon id sorts above its own, so of
 * two devices exactly one does. Where either puts no beacon id on the air
 * (an iPhone, a Linux desktop), both may: the double link is tolerated, and
 * the router delivers each envelope once all the same.
 *
 * **Pure**: the caller passes the facts; BluetoothManager carries out.
 */
class SmartBluetoothMeshLinks
{
public:
  /** @brief This device's links as they stand. **Deliberately bare camelCase fields**: a plain data holder. */
  struct Facts
  {
    int bareLinks{ 0 };         /**< GATT links up with no Message connection: in the mesh, or accepted and not yet anything. */
    int bareLinksInMesh{ 0 };   /**< ...of which in the mesh. */
    int meshDialsInFlight{ 0 }; /**< Dials for the mesh not answered yet. */
    int otherLinks{ 0 };        /**< Every other link up or dialed: Message connections, reads, contacts' dials. */
  };

  /** @brief One neighbour heard. **Deliberately bare camelCase fields**: a plain data holder. */
  struct Neighbour
  {
    QByteArray key;        /**< BluetoothBeaconMap::keyOf() of its sighting. */
    bool isLinked{ false }; /**< A link to it is up or dialed already. */
    bool isRefused{ false }; /**< It never confirmed a mesh subscription this rotation, or the pause after a failed one runs. */
  };

  /** @brief Whether neighbour is one this device dials or keeps for the mesh, link counts aside. */
  [[nodiscard]] static bool wantsNeighbour( const Neighbour& neighbour, const QByteArray& own_beacon_id );

  /**
   * @brief The links the queue of dials for the mesh sees as up: its maximum is bluetoothMeshLinks (SmartBluetoothReadQueue::next()).
   *
   * Its dials in flight are counted by the queue itself, so they are not in facts' sum here.
   */
  [[nodiscard]] static int dialLinksUp( const Facts& facts, const MeshConfig& config ) noexcept;

  /** @brief Whether a read just answered is kept as a mesh link instead of hung up: it takes no new link, only a mesh link's place. */
  [[nodiscard]] static bool keepsRead( const Facts& facts, const MeshConfig& config ) noexcept;

  /** @brief Whether a link with no Message connection, subscribed now, joins the mesh; refused, it is closed -- the newest goes. */
  [[nodiscard]] static bool admits( const Facts& facts, const MeshConfig& config ) noexcept;
};

#endif // MM_SMARTBLUETOOTHMESHLINKS_H
