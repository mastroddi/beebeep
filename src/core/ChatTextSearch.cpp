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

#include <QChar>

namespace
{

/** The sharp s, which full case folding writes as "ss". */
constexpr char16_t c_sharpS = 0x00DF;

/**
 * @brief Appends the folded form of text to folded: each code point decomposed, its marks dropped, case-folded.
 *
 * When origins is given, it receives, for each unit appended, the range of
 * text's code point the unit came from (its start and its end), so a match
 * in the folded text can be given back in the original one.
 */
void fold( QStringView text, QString& folded, QList<std::pair<qsizetype, qsizetype>>* origins )
{
  folded.reserve( folded.size() + text.size() );
  qsizetype index = 0;
  while( index < text.size() )
  {
    const qsizetype start = index;
    char32_t code_point = text.at( index ).unicode();
    if( QChar::isHighSurrogate( code_point ) && index + 1 < text.size() && text.at( index + 1 ).isLowSurrogate() )
    {
      code_point = QChar::surrogateToUcs4( text.at( index ), text.at( index + 1 ) );
      ++index;
    }
    ++index;

    const qsizetype before = folded.size();
    if( code_point < 0x80 )
    {
      // The common case without a QString of its own: ASCII folds by its case alone.
      folded += QChar( static_cast<char16_t>( code_point >= 'A' && code_point <= 'Z' ? code_point + ( 'a' - 'A' ) : code_point ) );
    }
    else
    {
      const QString decomposed = QString::fromUcs4( &code_point, 1 ).normalized( QString::NormalizationForm_KD );
      QString kept;
      for( const QChar unit : decomposed )
      {
        const QChar::Category category = unit.category();
        if( category != QChar::Mark_NonSpacing && category != QChar::Mark_SpacingCombining && category != QChar::Mark_Enclosing )
          kept += unit;
      }
      // Qt folds one unit to one unit: the sharp s, the one letter whose full folding is longer that no
      // decomposition reaches, is written out by hand ("\u1E9E" folds to it first).
      for( const QChar unit : kept.toCaseFolded() )
      {
        if( unit.unicode() == c_sharpS )
          folded += QLatin1StringView( "ss" );
        else
          folded += unit;
      }
    }

    if( origins )
    {
      for( qsizetype unit = before; unit < folded.size(); ++unit )
        origins->append( { start, index } );
    }
  }
}

} // namespace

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
    fold( m_query, m_foldedQuery, nullptr );
}

bool ChatTextSearch::matches( QStringView text ) const
{
  if( !isValid() || text.isEmpty() )
    return false;

  QString folded;
  fold( text, folded, nullptr );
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
  QList<std::pair<qsizetype, qsizetype>> origins;
  fold( text, folded, &origins );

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
