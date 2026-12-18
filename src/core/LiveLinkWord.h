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

#ifndef MM_LIVELINKWORD_H
#define MM_LIVELINKWORD_H

#include "CircleList.h"
#include "LinkDeclaration.h"

/**
 * @struct LiveLinkWord
 * @brief What one key declared of its circles on a link still up, and what it says against ours now.
 *
 * Kept per user and key (SightPeer): the word of the person's key
 * (Core::personKeyOf()) is theirs, another key's decides that key's own
 * links and nothing else. The person's stays on as a KeptLinkWord when
 * their link goes.
 */
struct LiveLinkWord
{
  LinkDeclaration declaration; /**< As it came, to be read again when our circles change. */
  CircleList shared;           /**< Those of our circles it shares, against our circles of now. */
  qint64 arrival{ 0 };         /**< Its arrival number, the counter Announces share (Core::m_sightDeclarationsArrived). */
};

#endif // MM_LIVELINKWORD_H
