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

#ifndef MM_SMARTNEWCOMERDIALS_H
#define MM_SMARTNEWCOMERDIALS_H

#include <QtGlobal>

/**
 * @class SmartNewcomerDials
 * @brief The node-wide budget of dials an announcement of an identity not yet known may cause: a token bucket and an in-flight cap.
 *
 * Anyone on the segment can sign an Announce under a fresh key, with a
 * forged source address, and every node would dial where it says: one
 * datagram, N connections from N innocent addresses. SmartDialer's own
 * bucket bounds all dials together; this one keeps the dials of strangers
 * from taking all of it -- the peers this node has linked to, the saved
 * addresses, a message waiting and a dial by hand never pass here.
 *
 * **Sized for a hundred PCs switched on at nine** (DialConfig): a burst of
 * 50 dials at once, then 5 a second, at most 50 in flight -- the hundredth
 * newcomer is dialed within ten seconds, and one refused is dialed at its
 * next Announce. A flood of fresh identities gets 5 dials a second from
 * each node, not one per datagram.
 *
 * **Decides, never acts**: the clock is passed in; the caller counts what
 * is in flight.
 */
class SmartNewcomerDials
{
public:
  SmartNewcomerDials() = default;

  /**
   * @brief Takes one dial from the budget, if there is one.
   * @param now_msecs A monotonic clock.
   * @param in_flight The newcomer dials started and not yet ended.
   * @param burst The bucket's size.
   * @param per_second The dials the bucket gets back each second; below 0 is read as 0.
   * @param max_in_flight The most newcomer dials in flight at once: none is taken while in_flight is at it or above.
   * @return True: dial; false: not now.
   */
  [[nodiscard]] bool take( qint64 now_msecs, int in_flight, int burst, int per_second, int max_in_flight );

private:
  double m_tokens{ -1.0 };   /**< Negative until the first take(): the bucket starts full. */
  qint64 m_lastMsecs{ 0 };
};

#endif // MM_SMARTNEWCOMERDIALS_H
