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
#ifndef MM_SMARTJUSTFOUND_H
#define MM_SMARTJUSTFOUND_H

#include "CoreTypes.h"

#include <QHash>
#include <QSet>

#include <functional>
#include <optional>

class QSettings;

/**
 * @class SmartJustFound
 * @brief Decides who is still "Just found" in the Users list: whom the last search found, for some minutes from when each was found.
 *
 * The next search starts again from nobody. Each person's minutes are
 * their own: who answered first is the first to lose the tag.
 *
 * **Measured on a clock that only goes forward**, never the system's time:
 * setting the clock, or a network that corrects it, neither keeps a tag
 * for hours nor takes it away at once. It counts the computer's sleep
 * (BootClock): a laptop opened the next morning has nobody just found.
 *
 * How long is `[Users] JustFoundMinutes` (minutesFrom()), in the
 * person's settings file or the administrator's. 0 shows no tag at all.
 */
class SmartJustFound
{
public:
  using MonotonicClock = std::function<qint64()>; /**< Milliseconds from any start, never back. */

  static constexpr int c_defaultMinutes = 30;
  static constexpr int c_mostMinutes = 24 * 60; /**< A day: later than that nobody is just found. */

  /**
   * @param minutes How long each person keeps the tag, held within 0 and c_mostMinutes.
   * @param clock The time; empty for BootClock's, which counts the time asleep. Tests give theirs.
   */
  explicit SmartJustFound( int minutes = c_defaultMinutes, MonotonicClock clock = {} );

  /**
   * @brief The minutes to use: the administrator's when given, else `Users/JustFoundMinutes`, else the default.
   *
   * A value that is no number is the default; one out of range is brought
   * to the nearest end. Nothing is written.
   */
  [[nodiscard]] static int minutesFrom( const QSettings& settings, const std::optional<int>& rc_minutes );

  /** @brief What the search numbered serial has found so far; another serial forgets whom the one before found. */
  void note( quint32 serial, const QSet<VNumber>& found );

  /** @brief Who carries the tag now. */
  [[nodiscard]] QSet<VNumber> users() const;

  /** @brief In how many milliseconds the next one loses it; nothing when nobody has it. */
  [[nodiscard]] std::optional<int> msecsToNextChange() const;

private:
  /** @brief What is left to user_id, in milliseconds; 0 or less: over. */
  [[nodiscard]] qint64 msecsLeft( VNumber user_id ) const;

  qint64 m_keptMsecs;
  MonotonicClock m_clock;
  quint32 m_serial{ 0 };
  QSet<VNumber> m_found;              /**< As the search says it now: who was blocked since is out. */
  QHash<VNumber, qint64> m_foundAt;   /**< When each was first seen found by this search. */
};

#endif // MM_SMARTJUSTFOUND_H
