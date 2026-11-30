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

#ifndef MM_GROUPDIGEST_H
#define MM_GROUPDIGEST_H

#include <QByteArray>

class GroupPayload;

/**
 * @namespace GroupDigest
 * @brief The 16-byte fingerprint of a CustomGroup's state, the one both sides of a connect compare instead of sending the snapshot.
 *
 * SHA-256, truncated to 16 bytes, over a fixed encoding of everything a
 * snapshot carries but the signatures: the four aspects and every trailing
 * aspect as their canonical signed bytes (GroupPayload::aspectBytes(),
 * trailingAspectBytes(): uuid sets sorted, the members' keys included), and
 * the members' identity cards, sorted. **Order-free**: two nodes that
 * learned the same state in different orders compute the same digest.
 *
 * **Deliberately a trigger, never a security check**: equal digests mean
 * "nothing to send", different ones "send me your snapshot", and the
 * snapshot is then judged aspect by aspect as any. A collision only delays
 * a heal until the group's next change.
 *
 * **The signatures are left out**: an admin re-signing a value it applied
 * (a leave) changes no value, and a node holding the same values under
 * another admin's signature has nothing to learn.
 */
namespace GroupDigest
{

/** @brief The digest's size in bytes. */
inline constexpr qsizetype c_size = 16;

/**
 * @brief The digest of the group payload describes.
 * @param payload A snapshot as Core builds it, with the members' cards.
 * @return c_size bytes.
 */
[[nodiscard]] QByteArray of( const GroupPayload& payload );

} // namespace GroupDigest

#endif // MM_GROUPDIGEST_H
