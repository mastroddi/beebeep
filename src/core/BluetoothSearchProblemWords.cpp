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

#include "BluetoothSearchProblemWords.h"

namespace BluetoothSearchProblemWords
{

QString problemWord( BluetoothSearchProblem problem )
{
  switch( problem )
  {
  case BluetoothSearchProblem::None:
    return QStringLiteral( "none" );
  case BluetoothSearchProblem::PasswordKeys:
    return QStringLiteral( "passwordKeys" );
  case BluetoothSearchProblem::PoweredOff:
    return QStringLiteral( "poweredOff" );
  case BluetoothSearchProblem::NoAdapter:
    return QStringLiteral( "noAdapter" );
  case BluetoothSearchProblem::LocationOff:
    return QStringLiteral( "locationOff" );
  case BluetoothSearchProblem::Permission:
    return QStringLiteral( "permission" );
  case BluetoothSearchProblem::Refused:
    return QStringLiteral( "refused" );
  case BluetoothSearchProblem::PasswordKeysMemory:
    return QStringLiteral( "passwordKeysMemory" );
  case BluetoothSearchProblem::PasswordUnreadable:
    return QStringLiteral( "passwordUnreadable" );
  case BluetoothSearchProblem::PasswordMissing:
    return QStringLiteral( "passwordMissing" );
  case BluetoothSearchProblem::TurnedOff:
    return QStringLiteral( "turnedOff" );
  case BluetoothSearchProblem::TurnedOffByAdministrator:
    return QStringLiteral( "turnedOffByAdministrator" );
  case BluetoothSearchProblem::TurnedOffByPerson:
    return QStringLiteral( "turnedOffByPerson" );
  case BluetoothSearchProblem::NumBluetoothSearchProblems:
    break;
  }
  return QString();
}

} // namespace BluetoothSearchProblemWords
