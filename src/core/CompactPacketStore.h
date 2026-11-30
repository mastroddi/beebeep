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


#ifndef MM_COMPACTPACKETSTORE_H
#define MM_COMPACTPACKETSTORE_H

#include <QByteArray>
#include <QList>
#include <QtGlobal>

/**
 * @class CompactPacketStore
 * @brief The frames a mesh relay keeps for links that come later: a byte budget, one link's share of it, the oldest out first, each frame until its own expiry.
 *
 * **One class used twice by CompactMeshRouter**: the Sealed store (private
 * texts and pieces, meshStoreBytes) and the square's (public BEEPs,
 * meshPublicStoreBytes). **Deliberately apart**: a private text never loses
 * a byte to the square, nor a BEEP to a full Sealed push.
 *
 * * **Bytes, never a count**: a frame larger than the whole budget is not
 *   kept and takes nothing out.
 * * **A link's share**: the frames from one link -- this node's own count
 *   as one more -- hold at most linkPercent of the budget, never less than
 *   the frame being added; past it that link's oldest goes.
 * * **Full**: the largest holder in bytes loses its oldest; on a tie, the
 *   one holding the oldest frame.
 * * **Expiry**: each frame carries its own instant (expire()); the order
 *   kept is the order added.
 */
class CompactPacketStore
{
public:
  /** @brief One frame kept. **Deliberately bare camelCase fields**: a plain data holder. */
  struct Entry
  {
    QByteArray key;              /**< The router's seen key of the envelope. */
    QByteArray frame;            /**< Hop byte and envelope, as it is written again. */
    int ingressLink{ 0 };        /**< The link it came from; the router's own id for this node's. */
    qint64 atMsecs{ 0 };         /**< When it was kept, monotonic milliseconds. */
    qint64 expiresAtMsecs{ 0 };  /**< When it leaves, monotonic milliseconds. */
  };

  /** @brief The budget in bytes (0 keeps nothing) and one link's share of it, in percent (clamped to 1-100). */
  void setLimits( qsizetype capacity_bytes, int link_percent ) noexcept;

  /**
   * @brief Keeps a frame, making room as the rules above say.
   * @return False when it is larger than the whole budget: nothing kept, nothing taken out.
   */
  bool add( const Entry& entry );

  /** @brief Drops every frame whose expiry has come. */
  void expire( qint64 now_msecs );

  /** @brief Drops every frame kept before cutoff_msecs: an expiry by age, for a store whose time is a live number. */
  void expireKeptBefore( qint64 cutoff_msecs );

  /** @brief Drops the frame of key, if kept; false when none was. */
  bool remove( const QByteArray& key );

  [[nodiscard]] bool contains( const QByteArray& key ) const;
  /** @brief The frame kept under key, or none. */
  [[nodiscard]] const Entry* find( const QByteArray& key ) const;
  /** @brief Every frame kept, oldest first. */
  [[nodiscard]] inline const QList<Entry>& entries() const noexcept;
  [[nodiscard]] inline qsizetype size() const noexcept;
  /** @brief The frames' bytes, what the budget bounds. */
  [[nodiscard]] inline qsizetype bytes() const noexcept;

private:
  /** @brief Removes one entry, its bytes with it; returns the next. */
  QList<Entry>::iterator erase( QList<Entry>::iterator entry );
  [[nodiscard]] qsizetype bytesFrom( int link ) const noexcept;

  qsizetype m_capacityBytes{ 0 };
  int m_linkPercent{ 50 };
  QList<Entry> m_entries; // oldest first
  qsizetype m_bytes{ 0 };
};

// Inline Functions
inline const QList<CompactPacketStore::Entry>& CompactPacketStore::entries() const noexcept { return m_entries; }
inline qsizetype CompactPacketStore::size() const noexcept { return m_entries.size(); }
inline qsizetype CompactPacketStore::bytes() const noexcept { return m_bytes; }

#endif // MM_COMPACTPACKETSTORE_H
