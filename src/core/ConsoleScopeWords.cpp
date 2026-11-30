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


#include "ConsoleScopeWords.h"

namespace ConsoleScopeWords
{

QString scopeWord( ConsoleScope scope )
{
  switch( scope )
  {
  case ConsoleScope::None:
    return QStringLiteral( "none" );
  case ConsoleScope::Read:
    return QStringLiteral( "read" );
  case ConsoleScope::User:
    return QStringLiteral( "user" );
  case ConsoleScope::Admin:
    return QStringLiteral( "admin" );
  case ConsoleScope::Debug:
    return QStringLiteral( "debug" );
  case ConsoleScope::NumConsoleScopes:
    break;
  }
  return QString();
}

bool scopeFromWord( const QString& word, ConsoleScope* scope )
{
  for( int value = 0; value < static_cast<int>( ConsoleScope::NumConsoleScopes ); ++value )
  {
    const ConsoleScope candidate = static_cast<ConsoleScope>( value );
    if( word == scopeWord( candidate ) )
    {
      *scope = candidate;
      return true;
    }
  }
  return false;
}

QStringList scopeWords()
{
  QStringList words;
  for( int value = 0; value < static_cast<int>( ConsoleScope::NumConsoleScopes ); ++value )
    words.append( scopeWord( static_cast<ConsoleScope>( value ) ) );
  return words;
}

} // namespace ConsoleScopeWords
