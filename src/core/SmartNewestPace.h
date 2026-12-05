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


#ifndef MM_SMARTNEWESTPACE_H
#define MM_SMARTNEWESTPACE_H

#include "CoreTypes.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QPair>

#include <optional>

/**
 * @class SmartNewestPace
 * @brief How often one kind of a peer's message is applied: a leading-and-trailing pace per peer, the newest kept.
 *
 * The first count in a window (window_msecs, from the first one) are applied at once; past them only the newest is
 * kept, and applied when the window ends -- it then opens the next. Core keeps one for a peer's preferences
 * (KeepaliveConfig::preferencesPaceCount, preferencesPaceWindowMsecs: applying them decodes up to 256 KiB, saves its
 * row and redraws) and one for its presence status (presencePaceCount, presencePaceWindowMsecs: each redraws the
 * users list): a peer that sends either in a loop would keep Core busy. **Deliberately the newest, never a queue**:
 * each message replaces the one before, so the last state is all an honest peer means; a person who flips several
 * settings within seconds is seen once, a window later.
 */
class SmartNewestPace
{
public:
  /** @brief The count at once and the window, each at least 1. */
  void setLimits( int count, int window_msecs ) noexcept;

  /**
   * @brief One message of user_id arrived at now_msecs.
   * @return True to apply it now; false when it waits, kept as the user's newest, for takeDue().
   */
  [[nodiscard]] bool admits( VNumber user_id, const QByteArray& bytes, qint64 now_msecs );

  /** @brief The waiting messages whose window ended by now_msecs: each the first of its user's next window. */
  [[nodiscard]] QList<QPair<VNumber, QByteArray>> takeDue( qint64 now_msecs );

  /** @brief Forgets user_id's window and what waits in it. */
  void forget( VNumber user_id );

  /** @brief How many users have a message waiting. */
  [[nodiscard]] qsizetype waitingCount() const;

private:
  /** @brief One user's window. **Deliberately bare camelCase fields**: a plain data holder. */
  struct Window
  {
    qint64 startMsecs{ 0 };
    int applied{ 0 };
    std::optional<QByteArray> waiting;
  };

  int m_count{ 4 };
  qint64 m_windowMsecs{ 60000 };
  QHash<VNumber, Window> m_windows;
};

#endif // MM_SMARTNEWESTPACE_H
