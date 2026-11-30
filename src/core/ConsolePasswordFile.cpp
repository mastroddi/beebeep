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


#include "ConsolePasswordFile.h"
#include "ConsoleScopeWords.h"

#include <QCryptographicHash>
#include <QFile>
#include <QList>

#include <openssl/crypto.h>

#include <algorithm>

namespace
{

/** What a UTF-8 editor on Windows may write first (PowerShell 5's Out-File, older Notepad): dropped, never part of a role. */
constexpr char c_utf8ByteOrderMark[] = "\xEF\xBB\xBF";

/** The one form a password is kept and compared in: its SHA-256, always 32 bytes, whatever the password's length. */
QByteArray passwordDigest( const QString& password )
{
  return QCryptographicHash::hash( password.toUtf8(), QCryptographicHash::Sha256 );
}

} // anonymous namespace

ConsolePasswordFile ConsolePasswordFile::fromFile( const QString& path, QString* error )
{
  QFile file( path );
  if( !file.open( QIODevice::ReadOnly ) )
  {
    *error = QStringLiteral( "console password file %1: cannot be read" ).arg( path );
    return ConsolePasswordFile();
  }

  QString parse_error;
  const ConsolePasswordFile password_file = parse( file.readAll(), &parse_error );
  if( password_file.isEmpty() )
    *error = QStringLiteral( "console password file %1: %2" ).arg( path, parse_error );
  return password_file;
}

ConsolePasswordFile ConsolePasswordFile::parse( const QByteArray& text, QString* error )
{
  ConsolePasswordFile password_file;
  // A NUL byte never appears in UTF-8 text: this is UTF-16 (PowerShell's > on Windows), whose roles would never match.
  if( text.contains( '\0' ) )
  {
    *error = QStringLiteral( "not UTF-8 text (saved as UTF-16?)" );
    return password_file;
  }

  const QByteArray utf8_text = text.startsWith( c_utf8ByteOrderMark ) ? text.mid( static_cast<qsizetype>( sizeof( c_utf8ByteOrderMark ) - 1 ) ) : text;
  const QList<QByteArray> lines = utf8_text.split( '\n' );
  for( int index = 0; index < lines.size(); ++index )
  {
    const QString line = QString::fromUtf8( lines.at( index ) );
    const int line_number = index + 1;
    if( line.trimmed().isEmpty() )
      continue;

    const int colon = line.indexOf( QLatin1Char( ':' ) );
    if( colon < 0 )
    {
      *error = QStringLiteral( "line %1 is not role:password (one line each for read:, user:, admin:)" ).arg( line_number );
      return ConsolePasswordFile();
    }

    const QString role = line.left( colon );
    ConsoleScope scope = ConsoleScope::None;
    if( role == QLatin1String( "debug" ) )
    {
      *error = QStringLiteral( "line %1: debug is given by --console-debug, never by a password" ).arg( line_number );
      return ConsolePasswordFile();
    }
    if( !ConsoleScopeWords::scopeFromWord( role, &scope ) || scope == ConsoleScope::None || scope == ConsoleScope::Debug )
    {
      // The role's own text is never repeated: in a mistyped file it may be a piece of a password.
      *error = QStringLiteral( "line %1: unknown role (read, user or admin)" ).arg( line_number );
      return ConsolePasswordFile();
    }

    const QString password = line.mid( colon + 1 ).trimmed();
    if( password.isEmpty() )
    {
      *error = QStringLiteral( "line %1: the %2 password is empty" ).arg( line_number ).arg( role );
      return ConsolePasswordFile();
    }
    if( password_file.hasRole( scope ) )
    {
      *error = QStringLiteral( "line %1: the role %2 is given twice" ).arg( line_number ).arg( role );
      return ConsolePasswordFile();
    }
    if( password_file.scopeFor( password ) != ConsoleScope::None )
    {
      *error = QStringLiteral( "line %1: the %2 password is also another role's" ).arg( line_number ).arg( role );
      return ConsolePasswordFile();
    }

    password_file.m_digests[ static_cast<int>( scope ) ] = passwordDigest( password );
  }

  if( password_file.isEmpty() )
    *error = QStringLiteral( "no role:password line (one line each for read:, user:, admin:)" );
  return password_file;
}

bool ConsolePasswordFile::isEmpty() const noexcept
{
  return std::all_of( m_digests.cbegin(), m_digests.cend(), []( const QByteArray& digest ) { return digest.isEmpty(); } );
}

bool ConsolePasswordFile::hasRole( ConsoleScope scope ) const noexcept
{
  const int index = static_cast<int>( scope );
  return index >= 0 && index < static_cast<int>( m_digests.size() ) && !m_digests.at( index ).isEmpty();
}

ConsoleScope ConsolePasswordFile::scopeFor( const QString& password ) const
{
  const QByteArray candidate = passwordDigest( password );
  ConsoleScope matched = ConsoleScope::None;
  for( int index = 0; index < static_cast<int>( m_digests.size() ); ++index )
  {
    const QByteArray& digest = m_digests.at( index );
    if( !digest.isEmpty() && CRYPTO_memcmp( candidate.constData(), digest.constData(), static_cast<std::size_t>( digest.size() ) ) == 0 )
      matched = static_cast<ConsoleScope>( index );
  }
  return matched;
}
