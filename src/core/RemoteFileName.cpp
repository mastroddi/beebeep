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

#include "RemoteFileName.h"
#include "FileTransferDestination.h"
#include "WindowsDeviceName.h"

#include <QRegularExpression>

#include <algorithm>

namespace
{

/** The longest extension kept whole when a name is cut: ".docx", ".tar.gz" and the like, never a whole tail. */
constexpr int c_maxKeptSuffix = 16;

/** @brief ZWNJ and ZWJ: format characters kept, deliberately. */
constexpr char32_t c_zeroWidthNonJoiner = 0x200C;
constexpr char32_t c_zeroWidthJoiner = 0x200D;

[[nodiscard]] bool isNotDrawnAsItself( char32_t code ) noexcept
{
  // **Every control, line or paragraph separator and format character, by category**: what is not drawn as itself
  // makes the name shown differ from the name saved. Qt draws nothing after U+009C, so "invoice.pdf" U+009C "x.rdp"
  // reads "invoice.pdf"; a line separator puts the real end on a line of its own; a bidirectional control reorders,
  // "invoice" U+202E "fdp.exe" reading "invoiceexe.pdf". **Deliberately not ZWNJ and ZWJ**: Persian and the Indic
  // scripts spell words with them, emoji sequences join with ZWJ, and zero-width as they are they hide nothing.
  switch( QChar::category( code ) )
  {
  case QChar::Other_Control:
  case QChar::Separator_Line:
  case QChar::Separator_Paragraph:
    return true;
  case QChar::Other_Format:
    return code != c_zeroWidthNonJoiner && code != c_zeroWidthJoiner;
  default:
    return false;
  }
}

/** @brief What a saved name may not hold: what is not drawn as itself, and what a file system reads as a path, a drive, a stream or a wildcard. */
[[nodiscard]] bool isForbidden( char32_t code ) noexcept
{
  if( isNotDrawnAsItself( code ) )
    return true;
  switch( code )
  {
  case U':':
  case U'*':
  case U'?':
  case U'"':
  case U'<':
  case U'>':
  case U'|':
  case U'/':
  case U'\\':
    return true;
  default:
    return false;
  }
}

/** @brief text with every code point is_replaced says, a surrogate pair whole, made one '_'. */
[[nodiscard]] QString replaceEach( const QString& text, bool ( *is_replaced )( char32_t ) noexcept )
{
  QString clean;
  clean.reserve( text.size() );
  for( qsizetype i = 0; i < text.size(); ++i )
  {
    char32_t code = text.at( i ).unicode();
    qsizetype units = 1;
    if( QChar::isHighSurrogate( code ) && i + 1 < text.size() && text.at( i + 1 ).isLowSurrogate() )
    {
      code = QChar::surrogateToUcs4( text.at( i ), text.at( i + 1 ) );
      units = 2;
    }
    if( is_replaced( code ) )
      clean.append( QLatin1Char( '_' ) );
    else
      clean.append( text.mid( i, units ) );
    i += units - 1;
  }
  return clean;
}

/**
 * @brief Whether text, which holds no '/', is a path Windows writes: a drive ("C:\a"), a root or a share ("\a", "\\host\a"), or one that goes through "." or "..".
 *
 * **Deliberately not any text with a '\'**: on Linux and macOS it is a letter of the name like another, and "back\slash.txt"
 * would arrive as "slash.txt". A relative Windows path without dots ("a\b.txt") is not told from such a name: its '\'
 * becomes '_', as safe, and nothing of it is lost.
 */
[[nodiscard]] bool isWindowsPath( const QString& text )
{
  static const QRegularExpression c_path( QStringLiteral( R"(^([A-Za-z]:)?\\|(^|\\)\.\.?\\)" ) );
  return c_path.match( text ).hasMatch();
}

/** @brief text's length in UTF-8, without making the bytes. */
[[nodiscard]] qsizetype utf8Size( QStringView text ) noexcept
{
  qsizetype size = 0;
  for( qsizetype i = 0; i < text.size(); ++i )
  {
    const char16_t code = text.at( i ).unicode();
    if( code < 0x80 )
      size += 1;
    else if( code < 0x800 )
      size += 2;
    else if( QChar::isHighSurrogate( code ) && i + 1 < text.size() && QChar::isLowSurrogate( text.at( i + 1 ).unicode() ) )
    {
      size += 4;
      ++i;
    }
    else
      size += 3; // a lone surrogate too: it is written as U+FFFD
  }
  return size;
}

/** @brief base shortened by whole characters, then by its trailing dots and spaces, until base + suffix fit max_characters UTF-16 units and max_bytes UTF-8 bytes. */
[[nodiscard]] QString cutToFit( QString base, const QString& suffix, qsizetype max_characters, qsizetype max_bytes )
{
  if( base.size() + suffix.size() > max_characters )
    base.truncate( std::max<qsizetype>( 0, max_characters - suffix.size() ) );
  const qsizetype suffix_bytes = utf8Size( suffix );
  while( !base.isEmpty() && utf8Size( base ) + suffix_bytes > max_bytes )
    base.chop( 1 );
  if( !base.isEmpty() && base.back().isHighSurrogate() )
    base.chop( 1 ); // never half a character
  while( base.endsWith( QLatin1Char( '.' ) ) || base.endsWith( QLatin1Char( ' ' ) ) )
    base.chop( 1 );
  return base;
}

} // anonymous namespace

namespace RemoteFileName
{

QString sanitized( const QString& remote_file_name )
{
  // The last component: after every '/', and after a '\' where what is left is a path of Windows, never where it is a name.
  QString last = remote_file_name.mid( remote_file_name.lastIndexOf( QLatin1Char( '/' ) ) + 1 );
  if( isWindowsPath( last ) )
    last = last.mid( last.lastIndexOf( QLatin1Char( '\\' ) ) + 1 );
  QString name = replaceEach( last, &isForbidden );
  while( name.endsWith( QLatin1Char( '.' ) ) || name.endsWith( QLatin1Char( ' ' ) ) )
    name.chop( 1 );
  // Only dots are gone by now ("." and ".." with them): nothing is left.
  if( name.isEmpty() )
    return QLatin1String( c_fallbackName );

  if( name.size() > c_maxCharacters || utf8Size( name ) > c_maxUtf8Bytes )
  {
    const qsizetype dot = name.lastIndexOf( QLatin1Char( '.' ) );
    const QString suffix = dot > 0 && name.size() - dot <= c_maxKeptSuffix ? name.mid( dot ) : QString();
    const QString base = cutToFit( name.left( dot > 0 && !suffix.isEmpty() ? dot : name.size() ), suffix, c_maxCharacters, c_maxUtf8Bytes );
    name = ( base.isEmpty() ? QLatin1String( c_fallbackName ) : base ) + suffix;
  }

  // Last of the cuts, so a name cut down to one ending in it is caught
  // too; the dot becomes '_', the same length, never past the caps.
  if( name.endsWith( FileTransferDestination::c_partialSuffix, Qt::CaseInsensitive ) )
    name[ name.size() - FileTransferDestination::c_partialSuffix.size() ] = QLatin1Char( '_' );

  if( isReservedWindowsDeviceName( name.section( QLatin1Char( '.' ), 0, 0 ).trimmed() ) )
    name.prepend( QLatin1Char( '_' ) );
  return name;
}

QString shownName( const QString& file_name )
{
  return replaceEach( file_name, &isNotDrawnAsItself );
}

} // namespace RemoteFileName
