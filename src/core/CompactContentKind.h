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


#ifndef MM_COMPACTCONTENTKIND_H
#define MM_COMPACTCONTENTKIND_H

#include <QtGlobal>

/**
 * @enum CompactContentKind
 * @brief What a compact packet says -- the byte in front of its content, inside the envelope.
 *
 * **Explicit values, append-only**, a trailing sentinel to range-check
 * untrusted input; 0 is never a kind. An envelope carries the kind as the
 * byte it received: one from the sentinel up is a newer build's content,
 * decoded without error and ignored by whoever dispatches it
 * (isValidCompactContentKind()).
 */
enum class CompactContentKind : quint8 {
  Text = 1,                 /**< A private chat message (CompactTextPayload). */
  Beep = 2,                 /**< To whoever hears it, the BEEP room (CompactBeepPayload). */
  Ack = 3,                  /**< "I have these message ids" (CompactAckPayload). */
  Presence = 4,             /**< The lease on a narrow link (CompactPresencePayload). */
  Announcement = 5,         /**< A venue's announcement, in a Public envelope (CompactAnnouncementPayload). */
  NumCompactContentKinds    /**< Sentinel one past the last real kind; never itself a kind. */
};

/** @brief True for a byte naming a kind this build knows: refuses 0 and anything from the sentinel up. */
[[nodiscard]] constexpr bool isValidCompactContentKind( quint8 value ) noexcept
{
  return value >= 1 && value < static_cast<quint8>( CompactContentKind::NumCompactContentKinds );
}

#endif // MM_COMPACTCONTENTKIND_H
