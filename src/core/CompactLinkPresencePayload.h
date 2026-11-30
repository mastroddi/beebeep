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


#ifndef MM_COMPACTLINKPRESENCEPAYLOAD_H
#define MM_COMPACTLINKPRESENCEPAYLOAD_H

#include <QByteArray>

/**
 * @class CompactLinkPresencePayload
 * @brief The envelope a central writes on a link it keeps for the mesh: its own presence, so the side that accepted the link knows whose it may be.
 *
 * The side that accepts a Bluetooth link sees neither the dialer's
 * beacon id nor its Identity on a link kept for the mesh: no Message
 * connection runs there, and the dialer's address is not the one it
 * advertises. A stack may refuse a dial of its own to that device while
 * the link stands, so the acceptor could never read who it is. The
 * dialer therefore writes its presence on the link itself, in a
 * link-local mesh frame (CompactMeshRouter::linkLocalFrame()): never
 * relayed nor stored, by this build or by a 6.0.0 router.
 *
 * Layout: `version 1 | kind 1 (CompactEnvelopeKind::LinkPresence) |
 * presence length 1 | presence`, the presence the same Tagged envelope the
 * dialer's presence characteristic serves. Fields are only ever appended
 * after the presence, a reader ignores trailing bytes and reads a higher
 * version.
 *
 * **Deliberately a hint, never an identity**: anyone can record a
 * presence and write it again within its rotation. The acceptor recognises
 * it as a read presence and may start a Message handshake on that link,
 * where the static key the link proves decides, as on every link.
 *
 * **Deliberately one frame, never pieces**: an envelope that would not
 * fit c_maxEnvelopeSize is not made (toByteArray() is empty) and the
 * dialer writes none -- the acceptor is then where it was before, and a
 * presence that grows must stay within the frame.
 */
class CompactLinkPresencePayload
{
public:
  CompactLinkPresencePayload() = default;

  /** @brief A link presence around presence, the Tagged envelope a presence characteristic serves. */
  explicit CompactLinkPresencePayload( const QByteArray& presence );

  /** @brief The presence carried; empty for an invalid payload. */
  [[nodiscard]] inline const QByteArray& presence() const noexcept;

  /** @brief The envelope; empty when there is no presence or the envelope would not fit one mesh frame. */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Reads an envelope taken from a link-local mesh frame.
   * @param bytes The envelope (untrusted).
   * @param ok Set to false for another kind, a truncated envelope or an empty presence.
   */
  [[nodiscard]] static CompactLinkPresencePayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

  /** @brief The beacon id inside a Tagged presence, read from its clear content; empty when it carries none or is no presence. */
  [[nodiscard]] static QByteArray beaconIdOf( const QByteArray& presence );

private:
  QByteArray m_presence;

};

inline const QByteArray& CompactLinkPresencePayload::presence() const noexcept { return m_presence; }

#endif // MM_COMPACTLINKPRESENCEPAYLOAD_H
