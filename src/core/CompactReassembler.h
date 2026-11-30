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


#ifndef MM_COMPACTREASSEMBLER_H
#define MM_COMPACTREASSEMBLER_H

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QPair>

class CompactFragmentPayload;

/**
 * @class CompactReassembler
 * @brief Puts the pieces of compact envelopes back together: pieces in, whole envelopes out.
 *
 * A group is keyed by (the link's source, where it has one -- a radio's
 * node id --, the piece's group). Pieces arrive in any order, a duplicate is
 * ignored, a piece whose count disagrees with its group's starts the group
 * again. A group is kept 10 minutes from its first piece, and at most 32 are
 * kept at once, the oldest dropped first (setLimits() changes both): a
 * resent message completes from whatever arrived meanwhile, and a hostile
 * sender cannot hold more than that.
 *
 * **Deliberately no check of the whole**: a whole made of two messages'
 * pieces fails its GCM tag or its signature, where every whole is checked
 * anyway.
 *
 * **Pure**: the caller passes the clock; nothing runs on its own.
 */
class CompactReassembler
{
public:
  /** @brief Constructs an empty reassembler for a link of at most max_pieces pieces a message. */
  explicit CompactReassembler( int max_pieces );

  /**
   * @brief Changes how long a group waits and how many wait at once, from the next piece on.
   * @param hold_msecs From a group's first piece; at least 1.
   * @param max_groups At least 1; a lower cap than the groups waiting drops the oldest at the next new group.
   */
  void setLimits( qint64 hold_msecs, int max_groups ) noexcept;

  /**
   * @brief Takes one piece.
   * @param source The link's source of the piece; empty where the link has none.
   * @param piece A decoded Fragment; one not well formed, or of more pieces than the link's maximum, is refused.
   * @param now_msecs The clock, monotonic milliseconds.
   * @return The whole envelope when this piece completes its group; empty otherwise.
   */
  [[nodiscard]] QByteArray add( const QByteArray& source, const CompactFragmentPayload& piece, qint64 now_msecs );

  /** @brief Drops the groups whose first piece is the hold or more before now_msecs. */
  void expire( qint64 now_msecs );

  /** @brief How many groups wait for pieces. */
  [[nodiscard]] inline qsizetype pendingGroups() const noexcept;

private:
  using Key = QPair<QByteArray, quint16>;

  /** @brief The pieces of one group so far. */
  struct Pending
  {
    qint64 firstSeenMsecs{ 0 };
    QList<QByteArray> pieces; // count entries, empty while missing
    int received{ 0 };
  };

  void dropOldest();

  int m_maxPieces;
  qint64 m_holdMsecs;
  qsizetype m_maxGroups;
  QHash<Key, Pending> m_pending;
};

// Inline Functions
inline qsizetype CompactReassembler::pendingGroups() const noexcept { return m_pending.size(); }

#endif // MM_COMPACTREASSEMBLER_H
