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

#ifndef MM_PREFERENCESEXCHANGE_H
#define MM_PREFERENCESEXCHANGE_H

#include <QByteArray>
#include <QtGlobal>

/**
 * @struct PreferencesExchange
 * @brief What each side sends the moment a link comes up, in place of its whole UserPreferences: its own preferences' digest and the one it holds of the peer's.
 *
 * **Deliberately a message of its own, neither in the Hello nor in the
 * Announce**: the sender must learn what the receiver holds of it, and
 * neither says that -- the Hello is the network thread's, sent before the
 * peer is resolved, and the Announce is one-way. Each side reads the
 * other's: a held digest that is not its own current one gets its whole
 * preferences at once; an own digest equal to the one it holds of the peer
 * means the copy it keeps is current. A fixed shape: packPreferencesExchange()
 * and unpackPreferencesExchange(), a leading format byte, fields that only grow.
 */
struct PreferencesExchange
{
  quint64 ownDigest{ 0 };  /**< preferencesDigestOf() the sender's own preferences as it sends them. */
  quint64 heldDigest{ 0 }; /**< preferencesDigestOf() the receiver's preferences as the sender holds them; 0 for none. */
};

/** @brief The bytes of exchange: the format byte, then the two digests big-endian. */
[[nodiscard]] QByteArray packPreferencesExchange( const PreferencesExchange& exchange );

/**
 * @brief Reads what packPreferencesExchange() wrote, by this or a newer build (later fields ignored).
 * @param bytes The message's data as received, untrusted.
 * @param ok Set to false on a stream shorter than the two digests; a version byte alone never refuses.
 */
[[nodiscard]] PreferencesExchange unpackPreferencesExchange( const QByteArray& bytes, bool* ok );

/**
 * @brief The digest of a UserPreferencesPayload's bytes: their SHA-256's first 8 bytes, never 0 (which means "none").
 *
 * **Deliberately a digest, not a stamp**: the app version, the system's
 * name and the plugins change the preferences without any edit of the
 * person's, and a digest of the bytes cannot forget one; the receiver
 * computes it from what it received, so it travels nowhere it is not needed.
 */
[[nodiscard]] quint64 preferencesDigestOf( const QByteArray& payload_bytes );

#endif // MM_PREFERENCESEXCHANGE_H
