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

#include "ShownPresence.h"
#include "User.h"
#include "UserFacts.h"

QString ShownPresence::keyOf( PresenceStatus status )
{
  switch( status )
  {
  case PresenceStatus::Available: return QString();
  case PresenceStatus::Busy:      return QStringLiteral( "busy" );
  case PresenceStatus::InCall:    return QStringLiteral( "inCall" );
  case PresenceStatus::Away:      return QStringLiteral( "away" );
  default:                        return QStringLiteral( "other" ); // Other, and a value no list names
  }
}

QString ShownPresence::keyOf( const User& user, const UserFacts& facts )
{
  if( !facts.effectiveContact || user.status() != User::Online )
    return QString();
  return keyOf( user.peerPresence().status );
}
