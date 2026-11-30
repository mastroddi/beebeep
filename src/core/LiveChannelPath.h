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

#ifndef MM_LIVECHANNELPATH_H
#define MM_LIVECHANNELPATH_H

#include <QString>

/**
 * @brief Where a session's live frames to one participant go right now.
 *
 * Decided per participant by SmartLiveChannelPath, told to the session
 * through PluginParticipantPath::channel. Local, never on the wire.
 */
enum class LiveChannelPath : quint8
{
  None = 0,    /**< No channel to this participant: no key material (not a pair of the star, a mode without the channel), or nothing proven and no direct link to fall back on -- frames are not sent. */
  Probing = 1, /**< Just opened, the two-way UDP proof not there yet: frames go over the direct TCP link meanwhile, so nothing is lost while the probe flies. */
  Udp = 2,     /**< Both sides hear each other over UDP: frames go as datagrams. */
  Tcp = 3,     /**< The fallback: UDP not proven, or silent for liveChannelProbeSecs -- frames go over the direct TCP link as Message::Type::LiveChannelFrame. */
  NumLiveChannelPaths
};

/** @brief The console's and the log's word for path: "none", "probing", "udp", "tcp". */
[[nodiscard]] inline QString liveChannelPathName( LiveChannelPath path )
{
  switch( path )
  {
  case LiveChannelPath::None: return QStringLiteral( "none" );
  case LiveChannelPath::Probing: return QStringLiteral( "probing" );
  case LiveChannelPath::Udp: return QStringLiteral( "udp" );
  case LiveChannelPath::Tcp: return QStringLiteral( "tcp" );
  case LiveChannelPath::NumLiveChannelPaths: break;
  }
  return QString();
}

#endif // MM_LIVECHANNELPATH_H
