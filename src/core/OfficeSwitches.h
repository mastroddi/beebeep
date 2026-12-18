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


#ifndef MM_OFFICESWITCHES_H
#define MM_OFFICESWITCHES_H

/**
 * @class OfficeSwitches
 * @brief What Settings > Office's switches put in use: the network password and the circles, under one master switch and the administrator's lock.
 *
 * Each option keeps its own switch and the master switch only says
 * whether any applies, so **turning the master off and on again leaves
 * each option as it was**: nothing is copied, every answer is computed.
 * **The administrator's lock** (`[Office] Locked` in the rc) holds the
 * master on, the password in use and the circles not paused, whatever the
 * person's stored switches say, and refuses every change of them.
 * **Circles the rc sets are the administrator's too**: neither the master
 * nor the pause takes them out of use.
 *
 * Pure: the caller states the facts, the stored switches included.
 */
class OfficeSwitches
{
public:
  /** @brief The facts: the person's stored switches and the administrator's rules. */
  struct Facts
  {
    bool locked = false;        /**< `[Office] Locked` in the rc. */
    bool enabled = true;        /**< The master switch as stored (`[Office] Enabled`). */
    bool usePassword = false;   /**< The password's own switch as stored (`[Network] UseNetworkPassword`). */
    bool circlesPaused = false; /**< The circles' own switch as stored (`[Circles] Paused`). */
    bool circlesByRc = false;   /**< The rc sets the circles (`[Circles] Names`). */
  };

  /** @brief Whether the master switch reads on. */
  [[nodiscard]] static bool isEnabled( const Facts& facts ) noexcept;

  /** @brief Whether the saved network password applies to the connections (a password must still be there). */
  [[nodiscard]] static bool passwordApplies( const Facts& facts ) noexcept;

  /** @brief Whether the circles count; false, this installation acts as one with none and keeps their names. */
  [[nodiscard]] static bool circlesApply( const Facts& facts ) noexcept;

  /** @brief Whether the person may change the master switch, the password's use or the circles' pause. */
  [[nodiscard]] static bool mayChangeSwitches( const Facts& facts ) noexcept;
};

#endif // MM_OFFICESWITCHES_H
