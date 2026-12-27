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

#include "TextRules.h"

#include <QList>
#include <QStringView>
#include <QTextBoundaryFinder>

#include <algorithm>
#include <limits>

namespace
{
constexpr char32_t c_zeroWidthNonJoiner = 0x200C;
constexpr char32_t c_zeroWidthJoiner = 0x200D;
constexpr char32_t c_firstTagCharacter = 0xE0020; // emoji subdivision flags (England, Scotland, Wales) are built from these
constexpr char32_t c_lastTagCharacter = 0xE007F;
constexpr int c_maxConsecutiveLineBreaks = 2;

/**
 * @brief How many UTF-16 units of input a kept visible character may take: what a field is cut to before any cleaning.
 *
 * **Deliberately a cut before the work**: normalising, scanning and
 * finding grapheme boundaries over the whole input made a peer's
 * 16-million-character field cost the receiving thread most of a second
 * and a quarter of a gigabyte, for a field that keeps a few hundred
 * characters. 32 units is more than any real visible character takes (a
 * family emoji is 11, a subdivision flag 14); text past it is cut sooner
 * than it would have been, never kept longer.
 */
constexpr qsizetype c_maxInputUnitsPerCharacter = 32;

/** @brief text cut to c_maxInputUnitsPerCharacter units per character max_length allows; whole when the limit is no limit. */
QString boundedInput( const QString& text, int max_length )
{
  if( max_length < 0 || static_cast<qsizetype>( max_length ) > std::numeric_limits<qsizetype>::max() / c_maxInputUnitsPerCharacter )
    return text;
  const qsizetype bound = std::max<qsizetype>( static_cast<qsizetype>( max_length ) * c_maxInputUnitsPerCharacter, c_maxInputUnitsPerCharacter );
  return text.size() > bound ? text.left( bound ) : text;
}
constexpr quint32 c_fallbackNameDigits = 1000000; // six decimal digits
constexpr quint32 c_fallbackNameFoldFactor = 31;

/** @brief prefix and six decimal digits folded from uuid: the user's and the group's stand-in names share the fold. */
QString foldedName( const QLatin1StringView prefix, const QUuid& uuid )
{
  // toRfc4122(), not toString() or qHash(): the RFC pins these 16 bytes and
  // their order, so the same uuid folds to the same digits on every
  // platform, every Qt version and every run. qHash() guarantees none of
  // that (QHash seeds itself randomly), and this name is both persisted
  // and sent to peers -- a Qt upgrade must not silently rename everybody.
  quint32 folded = 0;
  for( const char byte : uuid.toRfc4122() )
    folded = folded * c_fallbackNameFoldFactor + static_cast<quint8>( byte );

  return prefix + QStringLiteral( "%1" ).arg( folded % c_fallbackNameDigits, 6, 10, QLatin1Char( '0' ) );
}

/** @brief Code points no field ever keeps: controls, invisible formatting (bidi overrides included) except what emoji and some scripts need, line/paragraph separators, lone surrogates. */
bool isForbidden( char32_t code_point )
{
  switch( QChar::category( code_point ) )
  {
  case QChar::Other_Control:
  case QChar::Other_Surrogate:
  case QChar::Separator_Line:
  case QChar::Separator_Paragraph:
    return true;
  case QChar::Other_Format:
    return code_point != c_zeroWidthNonJoiner && code_point != c_zeroWidthJoiner
      && ( code_point < c_firstTagCharacter || code_point > c_lastTagCharacter );
  default:
    return false;
  }
}

/** @brief Whitespace a single line folds into one plain space: every Unicode space separator, and tab/line breaks before they would be dropped as controls. */
bool isFoldedIntoSpace( char32_t code_point )
{
  return code_point == U'\t' || code_point == U'\n' || code_point == U'\r' || code_point == 0x2028 || code_point == 0x2029
    || QChar::category( code_point ) == QChar::Separator_Space;
}

/** @brief The start offsets (UTF-16) of text's grapheme clusters, plus text.size() at the end. */
QList<qsizetype> graphemeBoundaries( const QString& text )
{
  QList<qsizetype> boundaries;
  QTextBoundaryFinder finder( QTextBoundaryFinder::Grapheme, text );
  for( qsizetype position = 0; position >= 0; position = finder.toNextBoundary() )
    boundaries.append( position );
  if( boundaries.isEmpty() || boundaries.last() != text.size() )
    boundaries.append( text.size() );
  return boundaries;
}

/** @brief One line: forbidden code points dropped, spaces collapsed, trimmed. */
QString cleanLine( const QString& line )
{
  QString result;
  result.reserve( line.size() );
  bool pending_space = false;

  for( const char32_t code_point : line.toUcs4() )
  {
    if( isFoldedIntoSpace( code_point ) )
    {
      pending_space = !result.isEmpty();
      continue;
    }
    if( isForbidden( code_point ) )
      continue;

    if( pending_space )
      result.append( QLatin1Char( ' ' ) );
    pending_space = false;
    result.append( QString::fromUcs4( &code_point, 1 ) );
  }

  return result;
}
}

namespace TextRules
{

QString cleanSingleLine( const QString& text, int max_length )
{
  return truncateAt( cleanLine( boundedInput( text, max_length ).normalized( QString::NormalizationForm_C ) ), max_length ).trimmed();
}

QString cleanMultiLine( const QString& text, int max_length )
{
  QString normalized = boundedInput( text, max_length ).normalized( QString::NormalizationForm_C );
  normalized.replace( QStringLiteral( "\r\n" ), QStringLiteral( "\n" ) );
  normalized.replace( QLatin1Char( '\r' ), QLatin1Char( '\n' ) );
  normalized.replace( QChar( 0x2028 ), QLatin1Char( '\n' ) );
  normalized.replace( QChar( 0x2029 ), QLatin1Char( '\n' ) );

  QStringList lines;
  int empty_run = 0;
  for( const QString& line : normalized.split( QLatin1Char( '\n' ) ) )
  {
    const QString cleaned = cleanLine( line );
    empty_run = cleaned.isEmpty() ? empty_run + 1 : 0;
    if( empty_run < c_maxConsecutiveLineBreaks )
      lines.append( cleaned );
  }

  QString joined = lines.join( QLatin1Char( '\n' ) );
  while( joined.startsWith( QLatin1Char( '\n' ) ) )
    joined.remove( 0, 1 );
  while( joined.endsWith( QLatin1Char( '\n' ) ) )
    joined.chop( 1 );

  return truncateAt( joined, max_length ).trimmed();
}

QString cleanName( const QString& text )
{
  return truncateAtByte( cleanSingleLine( text, c_maxNameLength ), c_maxNameUtf8Bytes ).trimmed();
}

QString cleanNameToWholeWords( const QString& text )
{
  const QString whole = cleanSingleLine( text, std::numeric_limits<int>::max() );
  const QString cut = cleanName( text );
  if( cut.size() >= whole.size() || whole.at( cut.size() ) == QLatin1Char( ' ' ) )
    return cut;
  const qsizetype last_space = cut.lastIndexOf( QLatin1Char( ' ' ) );
  return last_space > 0 ? cut.left( last_space ) : cut;
}

UserProfile cleanProfile( const UserProfile& profile )
{
  UserProfile cleaned = profile;
  cleaned.setDisplayName( cleanName( profile.displayName() ) );
  cleaned.setFirstName( cleanSingleLine( profile.firstName(), c_maxFirstNameLength ) );
  cleaned.setLastName( cleanSingleLine( profile.lastName(), c_maxLastNameLength ) );
  cleaned.setEmail( cleanSingleLine( profile.email(), c_maxEmailLength ) );
  cleaned.setPhoneNumber( cleanSingleLine( profile.phoneNumber(), c_maxPhoneNumberLength ) );
  cleaned.setLocation( cleanSingleLine( profile.location(), c_maxLocationLength ) );
  cleaned.setInfo( cleanMultiLine( profile.info(), c_maxInfoLength ) );
  return cleaned;
}

QString fallbackName( const QUuid& uuid )
{
  return foldedName( QLatin1StringView( "Bee-" ), uuid );
}

QString nameOrFallback( const QString& name, const QUuid& uuid )
{
  return name.isEmpty() ? fallbackName( uuid ) : name;
}

bool isOwnName( const QString& name, const QUuid& uuid )
{
  return !name.trimmed().isEmpty() && name != fallbackName( uuid );
}

QString groupFallbackName( const QUuid& uuid )
{
  return foldedName( QLatin1StringView( "Hive-" ), uuid );
}

QString groupNameOrFallback( const QString& name, const QUuid& uuid )
{
  return name.isEmpty() ? groupFallbackName( uuid ) : name;
}

NameProblem validateName( const QString& text )
{
  const QString cleaned = cleanSingleLine( text, std::numeric_limits<int>::max() );
  if( cleaned.isEmpty() )
    return NameProblem::Empty;
  if( !startsWithLetterOrDigit( cleaned ) )
    return NameProblem::FirstCharacterNotLetterOrDigit;
  if( visibleLength( cleaned ) > c_maxNameLength )
    return NameProblem::TooLong;
  if( cleaned.toUtf8().size() > c_maxNameUtf8Bytes )
    return NameProblem::TooManyBytes;
  return NameProblem::None;
}

bool hasMarkupBrackets( const QString& text ) noexcept
{
  return text.contains( QLatin1Char( '<' ) ) || text.contains( QLatin1Char( '>' ) );
}

bool startsWithLetterOrDigit( const QString& text )
{
  if( text.isEmpty() )
    return false;

  const char32_t first = text.at( 0 ).isHighSurrogate() && text.size() > 1
    ? QChar::surrogateToUcs4( text.at( 0 ), text.at( 1 ) )
    : text.at( 0 ).unicode();
  return QChar::isLetterOrNumber( first );
}

int visibleLength( const QString& text )
{
  return static_cast<int>( graphemeBoundaries( text ).size() - 1 );
}

QString truncateAt( const QString& text, int max_length )
{
  const QList<qsizetype> boundaries = graphemeBoundaries( text );
  const qsizetype graphemes = boundaries.size() - 1;
  if( graphemes <= max_length )
    return text;
  return text.left( boundaries.at( std::max( max_length, 0 ) ) );
}

QString cutToChatTextLimit( const QString& text )
{
  if( isChatTextWithinLimit( text ) )
    return text;
  // Two units past the limit are enough: a boundary at or before the limit depends only on what comes before it and the
  // character at it, which a surrogate pair makes two units -- one alone would read as a lone surrogate, a break of its own.
  const QList<qsizetype> boundaries = graphemeBoundaries( text.left( c_maxChatTextLength + 2 ) );
  qsizetype kept_end = 0;
  for( const qsizetype boundary : boundaries )
  {
    if( boundary > c_maxChatTextLength )
      break;
    kept_end = boundary;
  }
  return text.left( kept_end );
}

QString truncateAtByte( const QString& text, int max_bytes )
{
  if( text.toUtf8().size() <= max_bytes )
    return text;

  const QList<qsizetype> boundaries = graphemeBoundaries( text );
  qsizetype kept_end = 0;
  qsizetype kept_bytes = 0;
  for( qsizetype i = 1; i < boundaries.size(); ++i )
  {
    const qsizetype cluster_bytes = QStringView( text ).sliced( boundaries.at( i - 1 ), boundaries.at( i ) - boundaries.at( i - 1 ) ).toUtf8().size();
    if( kept_bytes + cluster_bytes > max_bytes )
      break;
    kept_bytes += cluster_bytes;
    kept_end = boundaries.at( i );
  }
  return text.left( kept_end );
}

int utf8Size( const QString& text )
{
  return static_cast<int>( text.toUtf8().size() );
}

bool isDefaultChatTextWithinLimit( const QString& text )
{
  return utf8Size( text ) <= c_maxDefaultChatUtf8Bytes;
}

bool isMeshBeepTextWithinLimit( const QString& text )
{
  return utf8Size( text ) <= c_maxMeshBeepUtf8Bytes;
}

QString cleanPresetMessageName( const QString& name )
{
  return cleanSingleLine( name, std::numeric_limits<int>::max() );
}

PresetMessageRefusal validatePresetMessage( const QString& name, const QString& text )
{
  if( text.trimmed().isEmpty() )
    return PresetMessageRefusal::EmptyText;
  if( !isChatTextWithinLimit( text ) )
    return PresetMessageRefusal::TextTooLong;
  if( visibleLength( cleanPresetMessageName( name ) ) > c_maxPresetMessageNameLength )
    return PresetMessageRefusal::NameTooLong;
  return PresetMessageRefusal::None;
}

} // namespace TextRules
