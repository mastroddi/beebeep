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


#ifndef MM_COMPACTPRESENCEPAYLOAD_H
#define MM_COMPACTPRESENCEPAYLOAD_H

#include <QByteArray>

#include <optional>

/**
 * @class CompactPresencePayload
 * @brief The lease on a narrow link: CompactContentKind::Presence, in a Tagged envelope (or Signed on a clear link).
 *
 *     version 2 | counter 8 | validity in minutes 2 | flags 1 | beacon id 16 | hop limit 1 (version 2)
 *
 * 29 bytes. The counter only
 * grows: it, not the receiver's clock, makes a replayed presence stale. On
 * the air it is the sender's common time slot (CompactTimeSlot), the same
 * number for everybody at one moment, so it says nothing about who sent it.
 * The validity says how long the claim holds, up to 45 days (a radio lease
 * is hours).
 *
 * The beacon id is the 16 random bytes a Bluetooth advertisement carries
 * until the next rotation; the slots of a Tagged envelope cover it, so a
 * recorded presence cannot vouch for another beacon id. Sixteen zero bytes
 * on the wire mean "none" (a link with no advertisement), and beaconId() is
 * then empty.
 *
 * The hop limit is the hop byte its sender wrote on it (0 for a presence
 * read directly, which never travels): the receiver tells how far the
 * sender is as that less the hops left, whatever its own limit. A version 1
 * presence has none (hopLimit() empty): the receiver takes its own.
 *
 * **Deliberately the flags kept as the byte received**: no bit is defined
 * yet, and a newer build's bit survives a round trip through this one.
 */
class CompactPresencePayload
{
public:
  /** @brief The size of the beacon id on the wire. */
  static constexpr qsizetype c_beaconIdSize = 16;

  CompactPresencePayload() = default;

  /** @brief Constructs a presence; a beacon_id of any size but c_beaconIdSize is "none". */
  CompactPresencePayload( quint64 counter, quint16 validity_minutes, quint8 flags = 0, const QByteArray& beacon_id = QByteArray(),
                          std::optional<quint8> hop_limit = std::nullopt );

  [[nodiscard]] inline quint64 counter() const noexcept;
  [[nodiscard]] inline quint16 validityMinutes() const noexcept;
  [[nodiscard]] inline quint8 flags() const noexcept;

  /** @brief The beacon id, c_beaconIdSize bytes; empty when the presence names none. */
  [[nodiscard]] inline const QByteArray& beaconId() const noexcept;
  /** @brief The hop limit its sender wrote; empty from a version 1 sender. This build always writes it, 0 when none is given. */
  [[nodiscard]] inline std::optional<quint8> hopLimit() const noexcept;

  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Decodes a content built by toByteArray(), by this or a newer build.
   * @param bytes The content's bytes (untrusted); trailing bytes are a newer build's fields, ignored.
   * @param ok Set to false only for a truncated stream.
   * @return The content; default-constructed on failure.
   */
  [[nodiscard]] static CompactPresencePayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  quint64 m_counter{ 0 };
  quint16 m_validityMinutes{ 0 };
  quint8 m_flags{ 0 };
  QByteArray m_beaconId;
  std::optional<quint8> m_hopLimit;
};

// Inline Functions
inline quint64 CompactPresencePayload::counter() const noexcept { return m_counter; }
inline quint16 CompactPresencePayload::validityMinutes() const noexcept { return m_validityMinutes; }
inline quint8 CompactPresencePayload::flags() const noexcept { return m_flags; }
inline const QByteArray& CompactPresencePayload::beaconId() const noexcept { return m_beaconId; }
inline std::optional<quint8> CompactPresencePayload::hopLimit() const noexcept { return m_hopLimit; }

#endif // MM_COMPACTPRESENCEPAYLOAD_H
