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


#ifndef MM_BLUETOOTHTURNEDOFF_H
#define MM_BLUETOOTHTURNEDOFF_H

#include "BluetoothSearchProblem.h"

#include <QSettings>
#include <QString>
#include <QtGlobal>

/**
 * @class BluetoothTurnedOff
 * @brief The one place that says whether this BeeBEEP leaves Bluetooth alone, and why: the administrator's beebeep.rc, the system (for now Windows), or the person's "Use Bluetooth" switch.
 *
 * Asked once at the start (CoreBootstrap) and told to Core before anything
 * of Bluetooth is made. Turned off, no thread, manager, advertiser, scanner
 * or adapter watch exists: the system's Bluetooth is never asked anything,
 * and the interface says so beside each option instead of offering it.
 * The person's switch is the one reason that comes and goes while BeeBEEP
 * runs (Core::setBluetoothUsed()).
 *
 * **Deliberately a decision taken while running, never an \#ifdef at each
 * use**: both answers are tried on any system. Bluetooth comes back on
 * Windows by changing byPlatform() alone.
 */
class BluetoothTurnedOff
{
public:
  BluetoothTurnedOff() = delete;

  /** @brief The person's switch, "Use Bluetooth": local only, never synced. */
  static constexpr auto c_settingsKey = "Bluetooth/Enabled";

  /** @brief True on a Windows build: the one thing to change the day Bluetooth works there. */
  [[nodiscard]] static constexpr bool byPlatform() noexcept
  {
#if defined( Q_OS_WIN )
    return true;
#else
    return false;
#endif
  }

  /** @brief Whether the person's "Use Bluetooth" switch is off in settings; never chosen, it is on. */
  [[nodiscard]] static bool byPerson( const QSettings& settings )
  {
    return !settings.value( QLatin1String( c_settingsKey ), true ).toBool();
  }

  /** @brief Whether problem says that Bluetooth is turned off here, by whomever, and not what a search met. */
  [[nodiscard]] static constexpr bool isReason( BluetoothSearchProblem problem ) noexcept
  {
    return problem == BluetoothSearchProblem::TurnedOffByAdministrator || problem == BluetoothSearchProblem::TurnedOff
           || problem == BluetoothSearchProblem::TurnedOffByPerson;
  }

  /**
   * @brief Why Bluetooth is turned off for this start: TurnedOffByAdministrator, TurnedOff, TurnedOffByPerson, or None where it is used.
   *
   * **The administrator first**: their word stands over `--bluetooth`, and
   * it is their name that is read on a system that leaves Bluetooth alone
   * by itself, since it stays true the day that system has it again. **The
   * person last**: theirs is the only reason they can take away, so it is
   * said only when it is the one thing to change. `--bluetooth` is a word
   * about the system and leaves their choice as it is.
   *
   * @param by_administrator RcPolicy::turnsBluetoothOff().
   * @param option `--bluetooth`'s word, "on" or "off"; anything else leaves it to the platform.
   * @param by_person byPerson().
   * @param by_platform byPlatform(); a parameter so that both platforms are tested on any machine.
   */
  [[nodiscard]] static BluetoothSearchProblem forThisStart( bool by_administrator, const QString& option, bool by_person, bool by_platform = byPlatform() )
  {
    if( by_administrator )
      return BluetoothSearchProblem::TurnedOffByAdministrator;
    if( option == QLatin1String( "off" ) || ( by_platform && option != QLatin1String( "on" ) ) )
      return BluetoothSearchProblem::TurnedOff;
    return by_person ? BluetoothSearchProblem::TurnedOffByPerson : BluetoothSearchProblem::None;
  }
};

#endif // MM_BLUETOOTHTURNEDOFF_H
