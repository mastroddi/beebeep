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

#include "ChatMentionScanner.h"

#include <QChar>
#include <QSet>
#include <QStringView>

namespace
{

/** The word after "@" that calls everyone -- see ChatMentionScanner::everyoneWord(). */
constexpr QStringView c_everyoneWord( u"all" );

/** @brief Whether code_point ends a word: a space, a punctuation mark, a symbol (an emoji). */
bool isSeparator( char32_t code_point ) noexcept
{
  return QChar::isSpace( code_point ) || QChar::isPunct( code_point ) || QChar::isSymbol( code_point );
}

/** @brief Whether an "@" at index starts a mention: the text's start, or a separator before it (a surrogate pair read whole). */
bool startsWord( const QString& text, qsizetype index ) noexcept
{
  if( index == 0 )
    return true;

  const QChar before = text.at( index - 1 );
  if( before.isLowSurrogate() && index >= 2 && text.at( index - 2 ).isHighSurrogate() )
    return isSeparator( QChar::surrogateToUcs4( text.at( index - 2 ), before ) );
  return isSeparator( before.unicode() );
}

/** @brief Whether a name ending at index ends there as a word: the text's end, or a separator after it. */
bool endsWord( const QString& text, qsizetype index ) noexcept
{
  if( index >= text.size() )
    return true;

  const QChar after = text.at( index );
  if( after.isHighSurrogate() && index + 1 < text.size() && text.at( index + 1 ).isLowSurrogate() )
    return isSeparator( QChar::surrogateToUcs4( after, text.at( index + 1 ) ) );
  return isSeparator( after.unicode() );
}

/** @brief Whether word, ignoring case, is spelt at index and ends there as a word. */
bool spellsAt( const QString& text, qsizetype index, QStringView word ) noexcept
{
  if( word.isEmpty() || text.size() - index < word.size() )
    return false;
  return QStringView( text ).mid( index, word.size() ).compare( word, Qt::CaseInsensitive ) == 0 && endsWord( text, index + word.size() );
}

} // anonymous namespace

QString ChatMentionScanner::everyoneWord()
{
  return c_everyoneWord.toString();
}

QList<ChatMention> ChatMentionScanner::scan( const QString& text, const QList<Member>& members, const QList<QUuid>& hints, const QUuid& local_user_uuid )
{
  QList<ChatMention> mentions;
  qsizetype index = text.indexOf( QLatin1Char( '@' ) );
  while( index >= 0 && mentions.size() < ChatMention::c_maxMentions )
  {
    if( !startsWord( text, index ) )
    {
      index = text.indexOf( QLatin1Char( '@' ), index + 1 );
      continue;
    }

    const qsizetype name_start = index + 1;
    qsizetype best_length = 0;
    QList<QUuid> candidates;
    QSet<QUuid> seen;
    for( const Member& member : members )
    {
      if( member.userUuid.isNull() || member.userUuid == local_user_uuid || seen.contains( member.userUuid ) )
        continue;
      if( member.name.size() < best_length || !spellsAt( text, name_start, member.name ) )
        continue;
      if( member.name.size() > best_length )
      {
        best_length = member.name.size();
        candidates.clear();
      }
      candidates.append( member.userUuid );
      seen.insert( member.userUuid );
    }

    // "@all" holds against a member called "all", never against a longer name ("@all hands").
    if( best_length <= c_everyoneWord.size() && spellsAt( text, name_start, c_everyoneWord ) )
    {
      mentions.append( ChatMention{ QUuid(), static_cast<quint32>( index ), static_cast<quint32>( 1 + c_everyoneWord.size() ) } );
      index = text.indexOf( QLatin1Char( '@' ), name_start + c_everyoneWord.size() );
      continue;
    }

    if( candidates.isEmpty() )
    {
      index = text.indexOf( QLatin1Char( '@' ), name_start );
      continue;
    }

    QList<QUuid> chosen;
    for( const QUuid& candidate : std::as_const( candidates ) )
    {
      if( hints.contains( candidate ) )
        chosen.append( candidate );
    }
    if( chosen.isEmpty() )
      chosen = candidates; // typed by hand: the text cannot tell them apart, so it calls both

    for( const QUuid& user_uuid : std::as_const( chosen ) )
    {
      if( mentions.size() >= ChatMention::c_maxMentions )
        break;
      mentions.append( ChatMention{ user_uuid, static_cast<quint32>( index ), static_cast<quint32>( 1 + best_length ) } );
    }
    index = text.indexOf( QLatin1Char( '@' ), name_start + best_length );
  }
  return mentions;
}
