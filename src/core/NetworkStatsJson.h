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


#ifndef MM_NETWORKSTATSJSON_H
#define MM_NETWORKSTATSJSON_H

#include <QJsonObject>

class Core;

/**
 * @class NetworkStatsJson
 * @brief What the network has cost so far, as one JSON object: the console's `network_stats` and the support file both read it here.
 *
 * **Deliberately one function for both readers**: a counter added to the network's numbers reaches the console and the file a
 * person hands over for help at once, and the two never disagree on a name. Called on Core's thread: it reads Core's state.
 */
class NetworkStatsJson
{
public:
  NetworkStatsJson() = delete;

  /** @brief Every counter of NetworkStats with the scaling parameters in force; never resets them. */
  [[nodiscard]] static QJsonObject of( Core& core );

  /**
   * @brief Every scaling parameter in force, from whichever store owns it.
   *
   * One object, several stores: `network_stats` and `set_parameter` both
   * report the whole set, so a CSV says under which numbers a window was
   * measured, whichever store each parameter lives in.
   */
  [[nodiscard]] static QJsonObject scalingParameters( const Core& core );
};

#endif // MM_NETWORKSTATSJSON_H
