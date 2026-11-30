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


#ifndef MM_PLUGINPARTICIPANTPATH_H
#define MM_PLUGINPARTICIPANTPATH_H

#include "LiveChannelPath.h"

#include <QMetaType>

/**
 * @brief How one participant of a session is reached right now: directly, through a relay, over Bluetooth, or not at all.
 *
 * The plugin decides, BeeBEEP informs: the host tells a session at start
 * and at every change how each participant is reached, with the smoothed
 * round-trip time Core::peerLinks() measures, and the plugin decides what
 * to do about it. Derived from what Core already knows: User::status(),
 * the primary link's class, and whether the relay routing table has a
 * next hop (**hopCount is 1 for any relayed path today**: the table knows
 * a next hop, not the route's length).
 */
struct PluginParticipantPath
{
  enum class Kind : quint8
  {
    None = 0,      /**< Offline, or no route: nothing reaches this participant now. */
    Direct = 1,    /**< A TCP link of our own. */
    Relay = 2,     /**< A TCP relay hop through another peer. */
    Bluetooth = 3, /**< A Bluetooth LE link. */
    NumKinds
  };

  Kind kind{ Kind::None };
  int hopCount{ 0 };       /**< 0 direct or none, 1 through a relay. */
  double rttMsecs{ -1.0 }; /**< The primary link's smoothed round-trip time; negative when unknown. */
  LiveChannelPath channel{ LiveChannelPath::None }; /**< Where the session's live frames to this participant go; None for a mode without the channel, or a pair it does not have. */

  [[nodiscard]] bool operator==( const PluginParticipantPath& other ) const = default;
};

Q_DECLARE_METATYPE( PluginParticipantPath )

#endif // MM_PLUGINPARTICIPANTPATH_H
