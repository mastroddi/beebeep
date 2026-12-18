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


#include "AddedAddressRow.h"

QString AddedAddressRow::originName( Origin origin )
{
  switch( origin )
  {
    case Origin::Added:         return QStringLiteral( "added" );
    case Origin::HostsFile:     return QStringLiteral( "hostsFile" );
    case Origin::Administrator: return QStringLiteral( "administrator" );
  }
  return QString();
}

QString AddedAddressRow::stateName( State state )
{
  switch( state )
  {
    case State::Online:       return QStringLiteral( "online" );
    case State::NotOnline:    return QStringLiteral( "notOnline" );
    case State::NoAnswer:     return QStringLiteral( "noAnswer" );
    case State::NameNotFound: return QStringLiteral( "nameNotFound" );
    case State::Network:      return QStringLiteral( "network" );
    case State::NotSearched:  return QStringLiteral( "notSearched" );
    case State::Blocked:      return QStringLiteral( "blocked" );
  }
  return QString();
}
