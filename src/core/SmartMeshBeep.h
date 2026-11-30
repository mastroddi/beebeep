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

#ifndef MM_SMARTMESHBEEP_H
#define MM_SMARTMESHBEEP_H

#include <QtGlobal>

/**
 * @class SmartMeshBeep
 * @brief Chooses whether a beep to the room also goes over the Bluetooth mesh, at most a burst and then one every refill.
 *
 * The room is whoever is there; its copies over Message links go as
 * always. The mesh copy is flooded only when it can matter: the local user
 * takes part in the room, the air is on, and either someone is reachable
 * only over the mesh, or a mesh link carrying no Message connection is up
 * (a device met only on the air -- a stranger who may relay to people out
 * of sight). On a LAN where everyone has a link it floods nothing.
 *
 * Then a token bucket: burst beeps at once, one more every refill. A beep
 * it holds back is not queued -- the room has no queue.
 *
 * **Pure**: the caller states the facts and passes the clock.
 */
class SmartMeshBeep
{
public:
  /** @brief What is true now. **Deliberately bare camelCase fields**: a plain data holder. */
  struct Facts
  {
    bool takesPart{ false };           // the local user takes part in the room
    bool onTheAir{ false };            // Bluetooth always-on is running
    bool someoneOnlyOverMesh{ false }; // a contact with a Mesh or Nearby claim and no link nor relay
    bool meshOnlyLinkUp{ false };      // a mesh link carrying no Message connection
  };

  /**
   * @param burst Beeps at once, at least 1.
   * @param refill_msecs One more every this long, at least 1.
   */
  explicit SmartMeshBeep( int burst = 3, qint64 refill_msecs = 20000 ) noexcept;

  /** @brief Changes the bucket from the next call on; what it holds is kept within the new burst. */
  void setLimits( int burst, qint64 refill_msecs ) noexcept;

  /** @brief Whether the facts make a mesh copy worth its airtime. */
  [[nodiscard]] static bool canMatter( const Facts& facts ) noexcept;

  /** @brief Whether admit() would flood a beep now, spending nothing: what the room asks when nobody is on the LAN. */
  [[nodiscard]] bool wouldAdmit( const Facts& facts, qint64 now_msecs ) const noexcept;

  /** @brief Whether to flood this beep now: canMatter() and a token, which it spends. */
  [[nodiscard]] bool admit( const Facts& facts, qint64 now_msecs ) noexcept;

private:
  /** @brief The credit at now_msecs: what is held, plus the time since the last admit(), at most the burst. */
  [[nodiscard]] qint64 creditAt( qint64 now_msecs ) const noexcept;

  int m_burst{ 3 };
  qint64 m_refillMsecs{ 20000 };
  qint64 m_creditMsecs{ 3 * 20000 }; // the bucket full: burst x refill
  qint64 m_lastMsecs{ -1 };          // the clock at the last admit(); -1 before the first
};

#endif // MM_SMARTMESHBEEP_H
