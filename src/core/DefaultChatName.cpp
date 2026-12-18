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


#include "DefaultChatName.h"

#include <QCoreApplication>

namespace
{

//: The name of the room that writes to everyone online right now: a name, keep BEEP as it is.
constexpr auto c_title = QT_TRANSLATE_NOOP( "DefaultChatName", "BEEP" );
//: The room's name over its chat and in the list of chats. %1 is BEEP; "Everyone" is all the people who can be reached now, as the one chat that writes to all of them: the word for people, never for "all the chats". Short: it shares its line with the time.
constexpr auto c_titleWithAudience = QT_TRANSLATE_NOOP( "DefaultChatName", "%1 (Everyone)" );

} // anonymous namespace

namespace DefaultChatName
{

QString title()
{
  return QCoreApplication::translate( "DefaultChatName", c_title );
}

QString titleWithAudience()
{
  return QCoreApplication::translate( "DefaultChatName", c_titleWithAudience ).arg( title() );
}

QString englishTitle()
{
  return QString::fromLatin1( c_title );
}

} // namespace DefaultChatName
