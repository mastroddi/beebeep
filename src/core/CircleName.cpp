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


#include "CircleName.h"
#include "TextRules.h"

#include <QCryptographicHash>
#include <QList>

#include <algorithm>
#include <limits>
#include <string_view>

namespace
{

constexpr char32_t c_zeroWidthNonJoiner = 0x200C;   // Persian writes it inside words
constexpr char32_t c_zeroWidthJoiner = 0x200D;      // Sinhala and Malayalam conjuncts need it
constexpr char32_t c_rightSingleQuotation = 0x2019; // the apostrophe a phone keyboard types
constexpr char32_t c_katakanaMiddleDot = 0x30FB;    // Japanese joins two words of a name with it
constexpr std::string_view c_allowedAsciiSymbols = " -_@[]{}()$%&.:#*!'/+";

/** @brief text cleaned as a single-line label, never cut: the length is checked, not imposed. */
[[nodiscard]] QString cleaned( const QString& text )
{
  return TextRules::cleanSingleLine( text, std::numeric_limits<int>::max() );
}

[[nodiscard]] bool isLetterOrDigit( char32_t code_point ) noexcept
{
  return QChar::isLetter( code_point ) || QChar::category( code_point ) == QChar::Number_DecimalDigit;
}

/** @brief One code point of NFKC form: a letter or digit of any script, a mark, a currency sign, or one of the few symbols. */
[[nodiscard]] bool isAllowedCompatibilityForm( char32_t code_point ) noexcept
{
  if( isLetterOrDigit( code_point ) || QChar::isMark( code_point ) || QChar::category( code_point ) == QChar::Symbol_Currency )
    return true;
  if( code_point < 0x80 )
    return c_allowedAsciiSymbols.find( static_cast<char>( code_point ) ) != std::string_view::npos;
  return code_point == c_zeroWidthNonJoiner || code_point == c_zeroWidthJoiner
    || code_point == c_rightSingleQuotation || code_point == c_katakanaMiddleDot;
}

/**
 * @brief True when code_point is allowed: judged on its NFKC form, so the
 * full-width parentheses and symbols an East Asian keyboard types count
 * as the ones they stand for.
 */
[[nodiscard]] bool isAllowed( char32_t code_point )
{
  const QString compatibility = QString::fromUcs4( &code_point, 1 ).normalized( QString::NormalizationForm_KC );
  for( const char32_t form : compatibility.toUcs4() )
  {
    if( !isAllowedCompatibilityForm( form ) )
      return false;
  }
  return true;
}

/** @brief The first code point of an already cleaned name that is not allowed, as written; empty when none. */
[[nodiscard]] QString refusedCharacterOfCleaned( const QString& cleaned_text )
{
  for( const char32_t code_point : cleaned_text.toUcs4() )
  {
    if( !isAllowed( code_point ) )
      return QString::fromUcs4( &code_point, 1 );
  }
  return QString();
}

/** @brief The rules over an already cleaned name. */
[[nodiscard]] CircleRefusal checkCleaned( const QString& cleaned_text )
{
  if( cleaned_text.isEmpty() )
    return CircleRefusal::Empty;
  if( TextRules::visibleLength( cleaned_text ) > CircleName::c_maxLength )
    return CircleRefusal::TooLong;
  if( cleaned_text.toUtf8().size() > CircleName::c_maxUtf8Bytes )
    return CircleRefusal::TooManyBytes;
  if( !refusedCharacterOfCleaned( cleaned_text ).isEmpty() )
    return CircleRefusal::CharacterNotAllowed;
  const QList<uint> code_points = cleaned_text.toUcs4();
  if( std::ranges::none_of( code_points, []( uint code_point ) { return isLetterOrDigit( code_point ); } ) )
    return CircleRefusal::NoLetterOrDigit;
  return CircleRefusal::None;
}

/**
 * @brief The key of an already cleaned name: NFKC, the typographic
 * apostrophe as the plain one, white space simplified again (NFKC may
 * turn a wide space into a plain one), case-folded.
 */
[[nodiscard]] QString keyOfCleaned( const QString& cleaned_text )
{
  QString key = cleaned_text.normalized( QString::NormalizationForm_KC );
  key.replace( QChar( static_cast<char16_t>( c_rightSingleQuotation ) ), QLatin1Char( '\'' ) );
  return key.simplified().toCaseFolded();
}

/**
 * @brief Three letters or digits from key's hash: the first four bytes of
 * its SHA-256, big-endian, modulo 36^3, in base 36 -- the same on every
 * platform and in every build.
 */
[[nodiscard]] QString suffixOf( const QString& key )
{
  constexpr quint32 c_suffixSpace = 36 * 36 * 36;
  constexpr char c_digits[] = "0123456789abcdefghijklmnopqrstuvwxyz";
  const QByteArray hash = QCryptographicHash::hash( key.toUtf8(), QCryptographicHash::Sha256 );
  quint32 value = ( static_cast<quint32>( static_cast<quint8>( hash.at( 0 ) ) ) << 24 ) | ( static_cast<quint32>( static_cast<quint8>( hash.at( 1 ) ) ) << 16 )
                  | ( static_cast<quint32>( static_cast<quint8>( hash.at( 2 ) ) ) << 8 ) | static_cast<quint32>( static_cast<quint8>( hash.at( 3 ) ) );
  value %= c_suffixSpace;
  QString suffix( 3, QLatin1Char( '0' ) );
  for( int i = 2; i >= 0; --i )
  {
    suffix[ i ] = QLatin1Char( c_digits[ value % 36 ] );
    value /= 36;
  }
  return suffix;
}

} // anonymous namespace

CircleName::CircleName( const QString& text, const QString& key )
 : m_text( text ),
   m_key( key )
{
}

CircleName CircleName::fromText( const QString& text, CircleRefusal* refusal )
{
  const QString cleaned_text = cleaned( text );
  const CircleRefusal why = checkCleaned( cleaned_text );
  if( refusal != nullptr )
    *refusal = why;
  if( why != CircleRefusal::None )
    return CircleName();
  return CircleName( cleaned_text, keyOfCleaned( cleaned_text ) );
}

CircleRefusal CircleName::check( const QString& text )
{
  return checkCleaned( cleaned( text ) );
}

QString CircleName::keyOf( const QString& text )
{
  return keyOfCleaned( cleaned( text ) );
}

QString CircleName::refusedCharacter( const QString& text )
{
  return refusedCharacterOfCleaned( cleaned( text ) );
}

CircleName CircleName::fitted( const QString& text, CircleRefusal* refusal )
{
  const QString cleaned_text = cleaned( text );
  const CircleRefusal why = checkCleaned( cleaned_text );
  if( why != CircleRefusal::TooLong && why != CircleRefusal::TooManyBytes )
    return fromText( cleaned_text, refusal );

  // The prefix is cut on visible characters, then shortened further while
  // its bytes and the suffix's would pass the cap.
  const QString suffix = QLatin1Char( '#' ) + suffixOf( keyOfCleaned( cleaned_text ) );
  QString prefix = TextRules::cleanSingleLine( cleaned_text, c_fittedPrefixLength );
  while( !prefix.isEmpty() && prefix.toUtf8().size() + suffix.size() > c_maxUtf8Bytes )
    prefix = TextRules::cleanSingleLine( prefix, TextRules::visibleLength( prefix ) - 1 );
  return fromText( prefix + suffix, refusal );
}
