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

#include "SmartBluetoothMeshLinks.h"
#include "BluetoothBeaconMap.h"

#include <algorithm>

bool SmartBluetoothMeshLinks::wantsNeighbour( const Neighbour& neighbour, const QByteArray& own_beacon_id )
{
  if( neighbour.isLinked || neighbour.isRefused )
    return false;
  // Either without a beacon id: no order to agree on, the double tolerated.
  if( own_beacon_id.isEmpty() || BluetoothBeaconMap::isDeviceKey( neighbour.key ) )
    return true;
  return neighbour.key > own_beacon_id;
}

int SmartBluetoothMeshLinks::dialLinksUp( const Facts& facts, const MeshConfig& config ) noexcept
{
  // Two budgets in one number for a queue that knows one maximum: the mesh
  // links within bluetoothMeshLinks, and every link within bluetoothMaxLinks.
  const int mesh_links = std::max( 0, config.bluetoothMeshLinks );
  const int reserved = std::max( 0, config.bluetoothMaxLinks - mesh_links );
  return std::max( facts.bareLinks, facts.bareLinks + facts.otherLinks - reserved );
}

bool SmartBluetoothMeshLinks::keepsRead( const Facts& facts, const MeshConfig& config ) noexcept
{
  return facts.bareLinks + facts.meshDialsInFlight < config.bluetoothMeshLinks;
}

bool SmartBluetoothMeshLinks::admits( const Facts& facts, const MeshConfig& config ) noexcept
{
  return facts.bareLinksInMesh < config.bluetoothMeshLinks;
}
