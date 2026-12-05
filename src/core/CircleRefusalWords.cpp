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


#include "CircleRefusalWords.h"

namespace CircleRefusalWords
{

QString refusalWord( CircleRefusal refusal )
{
  switch( refusal )
  {
  case CircleRefusal::Empty:
    return QStringLiteral( "circleNameEmpty" );
  case CircleRefusal::TooLong:
    return QStringLiteral( "circleNameTooLong" );
  case CircleRefusal::TooManyBytes:
    return QStringLiteral( "circleNameTooManyBytes" );
  case CircleRefusal::CharacterNotAllowed:
    return QStringLiteral( "circleCharacterNotAllowed" );
  case CircleRefusal::NoLetterOrDigit:
    return QStringLiteral( "circleNoLetterOrDigit" );
  case CircleRefusal::AlreadyListed:
    return QStringLiteral( "circleAlreadyListed" );
  case CircleRefusal::ListFull:
    return QStringLiteral( "circleListFull" );
  case CircleRefusal::Locked:
    return QStringLiteral( "circlesLocked" );
  case CircleRefusal::None:
  case CircleRefusal::NumCircleRefusals:
    break;
  }
  return QString();
}

QString refusalText( CircleRefusal refusal )
{
  switch( refusal )
  {
  case CircleRefusal::Empty:
    return QStringLiteral( "the name is empty" );
  case CircleRefusal::TooLong:
    return QStringLiteral( "the name is longer than 32 characters" );
  case CircleRefusal::TooManyBytes:
    return QStringLiteral( "the name is longer than 256 bytes" );
  case CircleRefusal::CharacterNotAllowed:
    return QStringLiteral( "the name holds a character that is not allowed" );
  case CircleRefusal::NoLetterOrDigit:
    return QStringLiteral( "the name holds no letter or digit" );
  case CircleRefusal::AlreadyListed:
    return QStringLiteral( "the circle is already in the list" );
  case CircleRefusal::ListFull:
    return QStringLiteral( "the list would pass ten circles or 320 bytes on the wire" );
  case CircleRefusal::Locked:
    return QStringLiteral( "set by the administrator" );
  case CircleRefusal::None:
  case CircleRefusal::NumCircleRefusals:
    break;
  }
  return QString();
}

} // namespace CircleRefusalWords
