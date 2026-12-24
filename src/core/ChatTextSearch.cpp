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

#include "ChatTextSearch.h"

#include "TextFold.h"

#include <QChar>


ChatTextSearch::ChatTextSearch( const QString& query )
  : m_query( query.trimmed() )
{
  // Counted on what was typed, in code points: an emoji is one character, a sharp s too.
  qsizetype code_points = 0;
  for( const QChar unit : std::as_const( m_query ) )
  {
    if( !unit.isLowSurrogate() )
      ++code_points;
  }
  if( code_points >= c_minimumLength )
    TextFold::append( m_query, m_foldedQuery );
}

bool ChatTextSearch::matches( QStringView text ) const
{
  if( !isValid() || text.isEmpty() )
    return false;

  const QString folded = TextFold::folded( text );
  return folded.contains( m_foldedQuery );
}

bool ChatTextSearch::matchesMessage( QStringView text, QStringView file_name ) const
{
  return matches( text ) || matches( file_name );
}

QList<ChatTextSearch::Range> ChatTextSearch::ranges( QStringView text ) const
{
  QList<Range> found;
  if( !isValid() || text.isEmpty() )
    return found;

  QString folded;
  QList<TextFold::Origin> origins;
  TextFold::append( text, folded, &origins );

  qsizetype from = 0;
  qsizetype covered = 0; // the original text already given to a range: a code point folded to two units is never in two
  while( ( from = folded.indexOf( m_foldedQuery, from ) ) >= 0 )
  {
    const qsizetype last = from + m_foldedQuery.size() - 1;
    const qsizetype start = origins.at( from ).first;
    const qsizetype end = origins.at( last ).second;
    if( start >= covered )
    {
      found.append( { start, end - start } );
      covered = end;
      from = last + 1;
    }
    else
    {
      ++from; // began inside a code point the previous range already holds: try one unit later
    }
  }
  return found;
}
