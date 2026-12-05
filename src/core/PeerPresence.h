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

#ifndef MM_PEERPRESENCE_H
#define MM_PEERPRESENCE_H

#include "PresenceStatus.h"

/**
 * @brief A linked peer's presence status as this side shows it: what, until when, and the sender's own time of it.
 *
 * Session-only, never persisted: kept on User beside status() while a link
 * is up, cleared with the last link. **Deliberately bare camelCase
 * fields**: a plain data holder.
 */
struct PeerPresence
{
  PresenceStatus status{ PresenceStatus::Available };
  qint64 endsAtMsecs{ 0 }; /**< On Core's monotonic clock; 0 lasts until the next one or the link. */
  qint64 setAtMsecs{ 0 }; /**< When the sender set it, by its own clock: compared only with its own earlier ones. */

  bool operator==( const PeerPresence& ) const = default;
};

#endif // MM_PEERPRESENCE_H
