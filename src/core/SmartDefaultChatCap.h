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

#ifndef MM_SMARTDEFAULTCHATCAP_H
#define MM_SMARTDEFAULTCHATCAP_H

#include "DefaultChatConfig.h"

#include <QList>
#include <QString>

#include <functional>

/**
 * @class SmartDefaultChatCap
 * @brief Decides whether a message may be sent to the room of whoever is online now.
 *
 * The room is capped at the connection budget, **100 people online in it
 * seen by this observer**, so a message to everybody is one write per
 * link that already exists and never N-1 dials. Above the cap the room
 * stays readable and sending is refused with the reason. The class
 * decides and never acts: `Core` tells it how many people online the
 * room would fan out to (on every tick and right before a send), and
 * asks it.
 *
 * **On the recent peak, with hysteresis**: disabled when the peak within
 * `peakWindowMsecs` reaches `maxOnlineUsers`, enabled again only once
 * it has come down to `resumeOnlineUsers` -- so a LAN hovering around
 * 100 does not grey and un-grey the composer every few seconds, and a
 * switch reboot (everybody offline for a moment) does not re-open it.
 *
 * **Bounded by construction**: the peak is kept as at most
 * `c_maxPeakBuckets` + 1 buckets, each the largest count seen within one
 * slice of the window, whatever the rate the counts arrive at -- a window
 * of 60 s told once a second holds ~61 of them.
 *
 * **The monotonic clock is injected**, never the wall clock: the window
 * must not stretch or shrink when somebody sets the system time.
 */
class SmartDefaultChatCap
{
public:
  /** Milliseconds on a monotonic clock -- QElapsedTimer in production, a counter in tests. */
  using MonotonicClock = std::function<qint64()>;

  /**
   * @brief Builds the decision with nothing seen yet: sending allowed.
   * @param config The cap, the resume threshold and the window.
   * @param monotonic_msecs The clock every instant is read from.
   */
  SmartDefaultChatCap( const DefaultChatConfig& config, MonotonicClock monotonic_msecs );

  SmartDefaultChatCap( const SmartDefaultChatCap& ) = delete;
  SmartDefaultChatCap& operator=( const SmartDefaultChatCap& ) = delete;
  SmartDefaultChatCap( SmartDefaultChatCap&& ) = delete;
  SmartDefaultChatCap& operator=( SmartDefaultChatCap&& ) = delete;

  /** @brief Replaces the numbers; the peak seen so far is kept and judged against them at the next noteOnlineUsers(). */
  void setConfig( const DefaultChatConfig& config ) noexcept;

  /**
   * @brief Records how many people online the room would fan out to right now, and re-decides.
   * @param online_users The size of the room's recipient set this instant (ourselves excluded).
   * @return True when this changed maySend(), either way -- the one moment Core announces it.
   */
  bool noteOnlineUsers( int online_users );

  /** @brief Whether a new message to the room may be sent now. */
  [[nodiscard]] inline bool maySend() const noexcept;

  /** @brief The count last told: how many a message to the room would reach now. */
  [[nodiscard]] inline int onlineUsers() const noexcept;

  /** @brief The largest count within the window as of the last noteOnlineUsers(): what the decision reads. */
  [[nodiscard]] inline int onlineUsersPeak() const noexcept;

  /** @brief Why sending is refused, in English for the console (the interface words it itself); empty while maySend(). */
  [[nodiscard]] QString refusalReason() const;

  /** @brief How many buckets the peak holds right now -- exposed for the bound's own test. */
  [[nodiscard]] inline int peakBucketCount() const noexcept;

  /** The window is split into at most this many buckets: its resolution, not a tuning number. */
  static constexpr int c_maxPeakBuckets = 60;

private:
  /**
   * @struct PeakBucket
   * @brief The largest count told within one slice of the window.
   */
  struct PeakBucket
  {
    qint64 startedAt;  /**< When the first count of this slice was told. */
    qint64 lastAt;     /**< When the latest count of this slice was told -- what ages it out. */
    int count;         /**< The largest of them. */
  };

  /** @brief Drops the buckets older than the window and recomputes m_onlineUsersPeak. */
  void prune( qint64 now_msecs );

  DefaultChatConfig m_config;
  MonotonicClock m_now;
  QList<PeakBucket> m_buckets;
  int m_onlineUsers = 0;
  int m_onlineUsersPeak = 0;
  bool m_maySend = true;
};

inline bool SmartDefaultChatCap::maySend() const noexcept { return m_maySend; }
inline int SmartDefaultChatCap::onlineUsers() const noexcept { return m_onlineUsers; }
inline int SmartDefaultChatCap::onlineUsersPeak() const noexcept { return m_onlineUsersPeak; }
inline int SmartDefaultChatCap::peakBucketCount() const noexcept { return static_cast<int>( m_buckets.size() ); }

#endif // MM_SMARTDEFAULTCHATCAP_H
