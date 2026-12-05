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


#ifndef MM_SMARTANSWERBUDGET_H
#define MM_SMARTANSWERBUDGET_H

#include <QHash>
#include <QHostAddress>
#include <QList>

/**
 * @class SmartAnswerBudget
 * @brief How many unicast answers one source address gets a window: a datagram's source is whatever its sender writes.
 *
 * PresenceAnnouncer answers a "new here" Announce, and a renewal its dials
 * never reached, by unicast to the datagram's source. A forger minting a key
 * per datagram makes each one a new id: without a budget per source, one
 * address would collect an answer per datagram, from every BeeBEEP that
 * hears it. Here an address gets at most perSource answers in any window,
 * counted when each is decided.
 *
 * **Deliberately bounded memory**: at most sourcesMax addresses are
 * remembered; once full, a new address is refused until an old one's
 * window has passed, never let in by forgetting an address still counted.
 */
class SmartAnswerBudget
{
public:
  /** @brief The limits (AnnounceConfig answersPerSource, answerSourceWindowSecs, answerSourcesMax); each at least 1. */
  void setLimits( int per_source, qint64 window_msecs, int sources_max );

  /** @brief True when source may be answered at now_msecs, and then counts that answer. */
  [[nodiscard]] bool takes( const QHostAddress& source, qint64 now_msecs );

  /** @brief Everything forgotten: a stop, or a network left. */
  void clear() noexcept;

private:
  /** @brief Drops the answers older than the window, and the addresses left with none. */
  void forgetExpired( qint64 now_msecs );

  int m_perSource{ 4 };
  qint64 m_windowMsecs{ 60000 };
  int m_sourcesMax{ 1024 };
  QHash<QHostAddress, QList<qint64>> m_answeredAt; ///< Per source address, the times of its answers inside the window, oldest first.
};

#endif // MM_SMARTANSWERBUDGET_H
