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

#include "ChatWebAddress.h"

#include <QRegularExpression>
#include <QUrl>

namespace
{

/** Where an address can start: a scheme, or "www." at the start of a word. */
const QRegularExpression c_addressStart( QStringLiteral( "\\b(?:https?://|www\\.)" ), QRegularExpression::CaseInsensitiveOption );

/** What ends an address: a space or a line break, or a character no address is written with. */
bool endsAddress( QChar character ) noexcept
{
  return character.isSpace() || character == QLatin1Char( '<' ) || character == QLatin1Char( '>' ) || character == QLatin1Char( '"' );
}

/** The punctuation that closes a sentence after an address, never its last character. */
bool closesSentence( QChar character ) noexcept
{
  return QStringView( u".,;:!?'\"" ).contains( character );
}

/** The bracket that opens closing, or a null character when closing closes none. */
QChar openingOf( QChar closing ) noexcept
{
  if( closing == QLatin1Char( ')' ) )
    return QLatin1Char( '(' );
  if( closing == QLatin1Char( ']' ) )
    return QLatin1Char( '[' );
  if( closing == QLatin1Char( '}' ) )
    return QLatin1Char( '{' );
  return QChar();
}

} // anonymous namespace

ChatWebAddress::ChatWebAddress( qsizetype start, qsizetype length, const QString& url )
  : m_start( start ),
    m_length( length ),
    m_url( url )
{
}

QList<ChatWebAddress> ChatWebAddress::find( QStringView text )
{
  QList<ChatWebAddress> found;
  qsizetype from = 0;
  while( from < text.size() )
  {
    const QRegularExpressionMatch start_match = c_addressStart.matchView( text, from );
    if( !start_match.hasMatch() )
      break;
    const qsizetype start = start_match.capturedStart();
    qsizetype end = start_match.capturedEnd();
    while( end < text.size() && !endsAddress( text.at( end ) ) )
      ++end;

    // Trailing punctuation and an unbalanced closing bracket belong to the sentence.
    while( end > start_match.capturedEnd() )
    {
      const QChar last = text.at( end - 1 );
      if( closesSentence( last ) )
      {
        --end;
        continue;
      }
      const QChar opening = openingOf( last );
      if( !opening.isNull() && text.sliced( start, end - start ).count( opening ) < text.sliced( start, end - start ).count( last ) )
      {
        --end;
        continue;
      }
      break;
    }

    const QStringView written = text.sliced( start, end - start );
    const bool has_scheme = !written.startsWith( u"www.", Qt::CaseInsensitive );
    const QString url = has_scheme ? written.toString() : QStringLiteral( "http://" ) + written.toString();
    const QUrl parsed( url );
    if( end > start_match.capturedEnd() && parsed.isValid() && !parsed.host().isEmpty() )
      found.append( ChatWebAddress( start, end - start, url ) );
    from = qMax( end, start_match.capturedEnd() );
  }
  return found;
}
