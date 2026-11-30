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


#ifndef MM_MESHSTATSJSON_H
#define MM_MESHSTATSJSON_H

#include <QJsonObject>

class MeshStats;

/**
 * @class MeshStatsJson
 * @brief What the Bluetooth mesh has carried so far, as one JSON object: the console's `mesh_stats` and the support file both read it here.
 *
 * The counters are atomics written on the Bluetooth thread, so any thread may read them.
 */
class MeshStatsJson
{
public:
  MeshStatsJson() = delete;

  /** @brief Every counter of stats; never resets them. */
  [[nodiscard]] static QJsonObject of( const MeshStats& stats );
};

#endif // MM_MESHSTATSJSON_H
