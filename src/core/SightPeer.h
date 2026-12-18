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

#ifndef MM_SIGHTPEER_H
#define MM_SIGHTPEER_H

#include "CoreTypes.h"

#include <QByteArray>
#include <QHashFunctions>

/**
 * @struct SightPeer
 * @brief Who a link's circles speak for: a user and the E2E key that link proved.
 *
 * **Never the user alone**: anyone can link under a person's uuid with a
 * key of their own. What that link declares, holds back or is refused for
 * is that key's, and says nothing of the person whose key is pinned.
 */
struct SightPeer
{
  VNumber userId{ ID_INVALID }; /**< The user the link was resolved to. */
  QByteArray key;               /**< The key its handshake proved; the pinned one for a link that proves none (a test fixture). */

  friend bool operator==( const SightPeer&, const SightPeer& ) = default;
  friend size_t qHash( const SightPeer& peer, size_t seed = 0 ) noexcept { return qHashMulti( seed, peer.userId, peer.key ); }
};

#endif // MM_SIGHTPEER_H
