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

#include "NameSearch.h"

#include "TextFold.h"

#include <QChar>

#include <algorithm>

namespace
{

/** @brief How many code points text holds: a character outside the first plane is one. */
qsizetype codePoints( QStringView text )
{
  return std::ranges::count_if( text, []( QChar unit ) { return !unit.isLowSurrogate(); } );
}

/** @brief Whether folded holds a word at index: a letter or a digit, after none or at the start. */
bool startsAWord( const QString& folded, qsizetype index )
{
  return folded.at( index ).isLetterOrNumber() && ( index == 0 || !folded.at( index - 1 ).isLetterOrNumber() );
}

} // namespace

NameSearch::NameSearch( const QString& query )
  : m_query( query.trimmed() )
{
  const QStringList words = m_query.simplified().split( QLatin1Char( ' ' ), Qt::SkipEmptyParts );
  for( const QString& typed : words )
  {
    // A part that begins with no letter or digit ("(pc") starts no word: looked for anywhere.
    Part part{ TextFold::folded( typed ), codePoints( typed ) >= c_anywhereMinLength };
    part.mayBeInsideAWord = part.mayBeInsideAWord || ( !part.folded.isEmpty() && !part.folded.at( 0 ).isLetterOrNumber() );
    if( !part.folded.isEmpty() )
      m_parts.append( part );
  }
}

bool NameSearch::matches( QStringView name ) const
{
  if( m_parts.isEmpty() )
    return true;
  if( name.isEmpty() )
    return false;

  const QString folded = TextFold::folded( name );
  return std::ranges::all_of( m_parts, [ &folded ]( const Part& part )
  {
    if( part.mayBeInsideAWord )
      return folded.contains( part.folded );
    for( qsizetype at = folded.indexOf( part.folded ); at >= 0; at = folded.indexOf( part.folded, at + 1 ) )
    {
      if( startsAWord( folded, at ) )
        return true;
    }
    return false;
  } );
}
