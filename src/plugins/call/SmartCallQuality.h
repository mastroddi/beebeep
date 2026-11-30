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

#ifndef MM_SMARTCALLQUALITY_H
#define MM_SMARTCALLQUALITY_H

#include "CallConfig.h"

#include <QList>
#include <QString>

#include <array>

/**
 * @brief Judges a call's connection as a person reads it -- Good, Fair or Poor -- from the counters both sides already exchange.
 *
 * Fed with the cumulative counters of each direction: what this side
 * hears (its jitter buffer's frames received and concealed, its target)
 * and what the far end hears of it (the same three, from the far end's
 * Stats). Over the latest qualityWindowMsecs a direction is **Poor** when
 * at least qualityPoorConcealedPercent of the frames due were concealed or
 * the jitter buffer's target reached qualityPoorTargetMsecs, **Fair** from
 * the Fair thresholds, **Good** below; the call is the worse of the two
 * directions -- a call one person hears badly is a bad call for both, as
 * the bars of Telegram's call panel say. Over the TCP fallback it is at
 * best Fair: the voice may lag whatever the counters say.
 *
 * **A worse verdict is shown at once, a better one only once it held for
 * qualityRecoverMsecs**: bars that flicker every two seconds say nothing,
 * a drop must not wait. **Unknown until a direction has half a window of
 * counters**: no verdict on a call's first seconds; once shown, a level
 * never goes back to Unknown.
 */
class SmartCallQuality
{
public:
  enum class Level
  {
    Unknown,
    Good,
    Fair,
    Poor
  };

  /** @brief Which way the voice goes: what this side hears, or what the far end hears of it. */
  enum class Direction
  {
    Heard,
    FarEndHeard,
    NumDirections
  };

  explicit SmartCallQuality( const CallConfig& config );

  /** @brief One direction's cumulative counters at now_msecs (a monotonic clock): frames received, frames concealed, the jitter buffer's target. */
  void addCounters( Direction direction, qint64 now_msecs, qint64 received, qint64 concealed, int target_msecs );
  /** @brief Judges the call at now_msecs and returns the level to show, the shown one held by the rule above. */
  Level judge( qint64 now_msecs, bool over_tcp );
  /** @brief The level judge() last returned. */
  [[nodiscard]] Level level() const noexcept { return m_shown; }

  /** @brief The level's word for the screen and the console: "good", "fair", "poor", or empty while Unknown. */
  [[nodiscard]] static QString levelName( Level level );

private:
  /** @brief Cumulative counters at one moment. */
  struct Sample
  {
    qint64 atMsecs = 0;
    qint64 received = 0;
    qint64 concealed = 0;
    int targetMsecs = 0;
  };

  [[nodiscard]] Level directionLevel( const QList<Sample>& samples ) const;

  CallConfig m_config;
  std::array<QList<Sample>, static_cast<int>( Direction::NumDirections )> m_samples; ///< Each direction's latest window, plus the last sample before it as the base
  Level m_shown = Level::Unknown;
  Level m_better = Level::Unknown; ///< A better level waiting to be shown, since m_betterSinceMsecs
  qint64 m_betterSinceMsecs = 0;
};

#endif // MM_SMARTCALLQUALITY_H
