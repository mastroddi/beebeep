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



#include "GroupRefusalWords.h"

namespace GroupRefusalWords
{

QString refusalWord( GroupRefusal refusal )
{
  switch( refusal )
  {
  case GroupRefusal::GroupNotFound:
    return QStringLiteral( "groupNotFound" );
  case GroupRefusal::NotAnAdmin:
    return QStringLiteral( "notAnAdmin" );
  case GroupRefusal::UserNotFound:
    return QStringLiteral( "userNotFound" );
  case GroupRefusal::NotAContact:
    return QStringLiteral( "notAContact" );
  case GroupRefusal::AlreadyAMember:
    return QStringLiteral( "alreadyAMember" );
  case GroupRefusal::NotAMember:
    return QStringLiteral( "notAMember" );
  case GroupRefusal::LocalUser:
    return QStringLiteral( "localUser" );
  case GroupRefusal::LegacyPeer:
    return QStringLiteral( "legacyPeer" );
  case GroupRefusal::TextTooLong:
    return QStringLiteral( "textTooLong" );
  case GroupRefusal::AlreadyInThatState:
    return QStringLiteral( "alreadyInThatState" );
  case GroupRefusal::HasAnAdmin:
    return QStringLiteral( "hasAnAdmin" );
  case GroupRefusal::GroupFull:
    return QStringLiteral( "groupFull" );
  case GroupRefusal::NoCircleWithAMember:
    return QStringLiteral( "noCircleWithAMember" );
  case GroupRefusal::Blocked:
    return QStringLiteral( "blocked" );
  case GroupRefusal::None:
  case GroupRefusal::NumGroupRefusals:
    break;
  }
  return QString();
}

QString refusalText( GroupRefusal refusal )
{
  switch( refusal )
  {
  case GroupRefusal::GroupNotFound:
    return QStringLiteral( "group not found" );
  case GroupRefusal::NotAnAdmin:
    return QStringLiteral( "the local user is not an admin of this group" );
  case GroupRefusal::UserNotFound:
    return QStringLiteral( "user not found" );
  case GroupRefusal::NotAContact:
    return QStringLiteral( "not a contact" );
  case GroupRefusal::AlreadyAMember:
    return QStringLiteral( "the user is already a member of this group" );
  case GroupRefusal::NotAMember:
    return QStringLiteral( "not a member of this group" );
  case GroupRefusal::LocalUser:
    return QStringLiteral( "the user is the local user" );
  case GroupRefusal::LegacyPeer:
    return QStringLiteral( "a 5.x peer cannot accept an invitation: it is added instead" );
  case GroupRefusal::TextTooLong:
    return QStringLiteral( "the text is too long" );
  case GroupRefusal::AlreadyInThatState:
    return QStringLiteral( "already in the requested state" );
  case GroupRefusal::HasAnAdmin:
    return QStringLiteral( "the group already has an admin" );
  case GroupRefusal::GroupFull:
    return QStringLiteral( "the group has the most members a group can have" );
  case GroupRefusal::NoCircleWithAMember:
    return QStringLiteral( "shares none of the admin's circles with a member" );
  case GroupRefusal::Blocked:
    return QStringLiteral( "the user is blocked" );
  case GroupRefusal::None:
  case GroupRefusal::NumGroupRefusals:
    break;
  }
  return QString();
}

} // namespace GroupRefusalWords
