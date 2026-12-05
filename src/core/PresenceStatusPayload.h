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

#ifndef MM_PRESENCESTATUSPAYLOAD_H
#define MM_PRESENCESTATUSPAYLOAD_H

#include "PresenceStatus.h"

#include <QByteArray>

/**
 * @class PresenceStatusPayload
 * @brief Network payload of a Message::Type::PresenceStatus: the sender's presence, sent over its direct links after the handshake.
 *
 * **Never in the Announce**: only peers linked to the sender see it.
 * **A fallback beside the status**: a newer BeeBEEP's status this one does
 * not know shows as its fallback, a status of this same list ("show me as
 * Busy"), and as PresenceStatus::Other when the fallback is unknown too --
 * see shown(). For the statuses this version writes the fallback is the
 * status itself. **Times never compared across clocks**: setAtMsecs is the
 * sender's own, compared only with its own earlier ones; the length is
 * relative (remainingSecs from now, 0 = until changed).
 *
 * Wire: a leading quint8 format version (1), the status (quint8), the
 * fallback (quint8), setAtMsecs (qint64) and remainingSecs (quint32).
 * Fields only grow; trailing bytes are ignored.
 */
class PresenceStatusPayload
{
public:
  /** @brief Constructs Available, set at 0, until changed. */
  PresenceStatusPayload() = default;

  /**
   * @brief Constructs the sender's status; its fallback is the status itself.
   * @param status A status below NumPresenceStatus.
   * @param set_at_msecs When the sender set it, by its own clock.
   * @param remaining_secs How long it lasts from now; 0 until changed.
   */
  PresenceStatusPayload( PresenceStatus status, qint64 set_at_msecs, quint32 remaining_secs );

  /** @brief Serialises the status. */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Reads a status; fails only on a truncated stream, never on an unknown status or version.
   * @param bytes The message's data.
   * @param ok Set false on failure.
   */
  [[nodiscard]] static PresenceStatusPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

  /** @return The status as this version shows it: the status if known, else its fallback if known, else PresenceStatus::Other. */
  [[nodiscard]] PresenceStatus shown() const noexcept;

  [[nodiscard]] inline quint8 rawStatus() const noexcept { return m_status; }
  [[nodiscard]] inline quint8 rawFallback() const noexcept { return m_fallback; }
  [[nodiscard]] inline qint64 setAtMsecs() const noexcept { return m_setAtMsecs; }
  [[nodiscard]] inline quint32 remainingSecs() const noexcept { return m_remainingSecs; }

private:
  quint8 m_status{ 0 };
  quint8 m_fallback{ 0 };
  qint64 m_setAtMsecs{ 0 };
  quint32 m_remainingSecs{ 0 };
};

#endif // MM_PRESENCESTATUSPAYLOAD_H
