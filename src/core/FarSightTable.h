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


#ifndef MM_FARSIGHTTABLE_H
#define MM_FARSIGHTTABLE_H

#include "CoreTypes.h"
#include "NetworkAddress.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QQueue>
#include <QUuid>

#include <functional>
#include <optional>

/**
 * @class FarSightTable
 * @brief What a peer list told us of people we have no link to: each one's own token list, and our verdict on it.
 *
 * A far subject is judged by the list it made itself (CircleSubjectToken),
 * which a hop copies into its gossip entry without reading: in sight when it
 * shares one of our circles, or when neither of us has any. **Three things
 * read alike, as "no circles"**: a list of none, an entry with no list, and
 * no entry here at all -- a receiver with circles makes no hint of such a
 * subject; one with none does. The subject's own end is the guard: what it
 * does not accept it drops; the verdict here is only economy.
 *
 * In memory, bounded (setMax()): past it the entry noted longest ago goes,
 * and reads as no list. The key each list was judged with is kept with it,
 * so that our circles changing judges every list again without the gossip;
 * a subject's key change drops its entry (forget()).
 */
class FarSightTable
{
public:
  /** @brief One subject's list, the key it is bound to, who reported it, and our verdict. */
  struct Entry
  {
    QUuid subject;               /**< Whose list. */
    QList<QByteArray> tokens;    /**< Its own list, as the entry carried it: at most CircleSubjectToken::c_maxCount. */
    QByteArray key;              /**< The subject's E2E key the tokens were read with; empty: none known, nothing shared. */
    VNumber reporter{ ID_INVALID }; /**< The peer whose gossip carried it: the one to ask for its card. */
    NetworkAddress address;      /**< Where the entry said it listens: dialed when our circles bring it into sight. */
    bool inSight{ false };       /**< Our verdict, at the last note() or rejudge(). */
  };

  /** @brief At most max_entries kept; the oldest go at once when fewer are allowed. */
  void setMax( int max_entries );

  /** @brief Keeps entry, replacing the subject's earlier one; returns the verdict it replaced, if any. */
  std::optional<bool> note( const Entry& entry );

  /** @brief Our verdict on subject, or none when no list of it is kept. */
  [[nodiscard]] std::optional<bool> verdict( const QUuid& subject ) const;

  /** @brief subject's entry, or none. */
  [[nodiscard]] std::optional<Entry> entry( const QUuid& subject ) const;

  /** @brief Drops subject's entry: its key changed, or it is linked now. */
  void forget( const QUuid& subject );

  /** @brief Judges every entry again with judge; returns the subjects whose verdict changed. */
  [[nodiscard]] QList<QUuid> rejudge( const std::function<bool( const Entry& )>& judge );

  [[nodiscard]] inline qsizetype size() const noexcept;
  void clear();

private:
  void evictOver( int max_entries );

  int m_max{ 0 };
  quint64 m_stamp{ 0 };
  QHash<QUuid, std::pair<Entry, quint64>> m_entries; // with the stamp of its last note()
  QQueue<std::pair<QUuid, quint64>> m_order;         // oldest first; a pair whose stamp is no longer its entry's is stale
};

inline qsizetype FarSightTable::size() const noexcept { return m_entries.size(); }

#endif // MM_FARSIGHTTABLE_H
