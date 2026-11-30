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

#ifndef MM_SMARTLOCALNETWORKREACH_H
#define MM_SMARTLOCALNETWORKREACH_H

#include "DiscoveryWriteCounts.h"

#include <QtGlobal>

/**
 * @class SmartLocalNetworkReach
 * @brief Whether the system refuses every discovery write on every network this computer is on: macOS's Local Network permission refused.
 *
 * macOS lets an app reach the local network only once the person allowed
 * it (Privacy & Security > Local Network). Refused, BeeBEEP sees nobody,
 * and nothing tells the person why. The network thread feeds this class
 * every discovery round: the IPv4 broadcast writes to each joined network.
 *
 * **In force after Params::rounds rounds in a row whose every write was
 * refused as unreachable, the first of them at least Params::msecs ago**:
 * a single failing round may be a network going away. A round with
 * nothing to write to (no interface up with a broadcast address) is no
 * evidence: it resets the count and clears the state, which the offline
 * state owns. **It clears at the first round in which one write goes.**
 *
 * **Deliberately the one place to change** if the system's error is not
 * the one expected: the sign is the input, DiscoveryWriteCounts::unreachable.
 * The error while macOS's question is still unanswered, against refused,
 * is unproved.
 *
 * **Decides, never acts**: a pure object on the network thread, the clock
 * passed in.
 */
class SmartLocalNetworkReach
{
public:
  /**
   * @struct Params
   * @brief The numbers, from KeepaliveConfig's `[Scaling]` names.
   *
   * **Deliberately bare camelCase fields**: a plain data holder.
   */
  struct Params
  {
    int rounds{ 3 };       /**< Failing rounds in a row before it is in force. */
    qint64 msecs{ 10000 }; /**< ...the first of them at least this long ago. */
  };

  SmartLocalNetworkReach() = default;

  SmartLocalNetworkReach( const SmartLocalNetworkReach& ) = delete;
  SmartLocalNetworkReach& operator=( const SmartLocalNetworkReach& ) = delete;
  SmartLocalNetworkReach( SmartLocalNetworkReach&& ) = delete;
  SmartLocalNetworkReach& operator=( SmartLocalNetworkReach&& ) = delete;

  /**
   * @brief One discovery round was written.
   * @param counts What its writes did.
   * @param now_msecs A monotonic clock.
   * @param params The numbers in force now.
   * @return True when isRefused() changed.
   */
  [[nodiscard]] bool noteRound( const DiscoveryWriteCounts& counts, qint64 now_msecs, const Params& params );

  /** @brief Forgets everything (the network stopped). True when isRefused() changed. */
  [[nodiscard]] bool clear();

  /** @brief Every discovery write is refused, long enough to say it. */
  [[nodiscard]] inline bool isRefused() const noexcept;

  /** @brief The system's error text of the last refused write; empty when none. */
  [[nodiscard]] inline const QString& lastErrorText() const noexcept;

private:
  int m_failingRounds{ 0 };          /**< Failing rounds in a row. */
  qint64 m_firstFailingMsecs{ 0 };   /**< When the first of them was written. */
  bool m_refused{ false };
  QString m_lastErrorText;
};

inline bool SmartLocalNetworkReach::isRefused() const noexcept { return m_refused; }
inline const QString& SmartLocalNetworkReach::lastErrorText() const noexcept { return m_lastErrorText; }

#endif // MM_SMARTLOCALNETWORKREACH_H
