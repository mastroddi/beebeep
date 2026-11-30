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

#include <algorithm>

namespace
{

/** The longest extension kept whole when a name is cut: ".docx", ".tar.gz" and the like, never a whole tail. */
constexpr int c_maxKeptSuffix = 16;

[[nodiscard]] bool isForbidden( QChar ch ) noexcept
{
  const char16_t code = ch.unicode();
  if( code < 0x20 || code == 0x7F )
    return true;
  // Bidirectional controls reorder what is shown: "invoice" U+202E "fdp.exe" reads as "invoiceexe.pdf".
  if( code == 0x061C || code == 0x200E || code == 0x200F || ( code >= 0x202A && code <= 0x202E ) || ( code >= 0x2066 && code <= 0x2069 ) )
    return true;
  switch( code )
  {
  case u':':
  case u'*':
  case u'?':
  case u'"':
  case u'<':
  case u'>':
  case u'|':
  case u'/':
  case u'\\':
    return true;
  default:
    return false;
  }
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
  // The last component, on either separator: "a/b\c" is "c" on every platform.
  const qsizetype last_separator = std::max( remote_file_name.lastIndexOf( QLatin1Char( '/' ) ), remote_file_name.lastIndexOf( QLatin1Char( '\\' ) ) );
  QString name = remote_file_name.mid( last_separator + 1 );

  for( QChar& ch : name )
  {
    if( isForbidden( ch ) )
      ch = QLatin1Char( '_' );
  }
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

} // namespace RemoteFileName
