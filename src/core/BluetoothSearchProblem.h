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

#ifndef MM_BLUETOOTHSEARCHPROBLEM_H
#define MM_BLUETOOTHSEARCHPROBLEM_H

#include <QtGlobal>

/**
 * @brief Why the last Bluetooth search did not go on the air: what the backends name, Core keeps and Find users says under its switch.
 *
 * **A state, not a log line**: most causes arrive late (a scan that
 * started reports the adapter powered off a moment after), so the cause of
 * the last search is kept by Core (Core::bluetoothSearchProblem()) for the
 * line under the switch and the console's `status`.
 * BluetoothSearchProblemWords gives each value its word. **Explicit
 * values, append-only**, as NetworkStartProblem's; NumBluetoothSearchProblems
 * bounds a walk.
 */
enum class BluetoothSearchProblem : quint8
{
  None = 0,         /**< Searching, or no search tried yet. */
  PasswordKeys = 1, /**< The network password's keys could not be derived, the encryption library failing; never a fallback to clear, so no Bluetooth at all. */
  PoweredOff = 2,   /**< The system's Bluetooth is switched off. */
  NoAdapter = 3,    /**< No Bluetooth adapter, or none this platform can search with. */
  LocationOff = 4,  /**< The location service is off, which an older Android requires for a scan. */
  Permission = 5,   /**< The system refused the Bluetooth permission after it was allowed (taken away since). */
  Refused = 6,      /**< The adapter refused to advertise or scan for any other reason. */
  PasswordKeysMemory = 7, /**< The network password's keys could not be derived for want of free memory; the next search tries again. */
  PasswordUnreadable = 8, /**< A network password is wanted but the keyring did not give it: no Bluetooth, never the open air. */
  PasswordMissing = 9,    /**< A network password is wanted but none is stored on this device: no Bluetooth, never the open air. */
  TurnedOff = 10,         /**< This BeeBEEP leaves Bluetooth alone on this system (BluetoothTurnedOff): from the start, for the whole run. */
  TurnedOffByAdministrator = 11, /**< As TurnedOff, by the administrator's beebeep.rc (`[Bluetooth] Enabled=false`). */
  TurnedOffByPerson = 12, /**< As TurnedOff, by the person's own "Use Bluetooth" switch: until they turn it on again, no restart needed. */
  NumBluetoothSearchProblems
};

#endif // MM_BLUETOOTHSEARCHPROBLEM_H
