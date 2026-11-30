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

#include "ChatArchiveLink.h"
#include "ChatArchiveMarkup.h"

#include <QDir>
#include <QRegularExpression>
#include <QUrl>

namespace
{

constexpr QLatin1StringView c_fileScheme( "file" );
constexpr QLatin1StringView c_folderScheme( "beeshowfileinfolder" );
constexpr QLatin1StringView c_oldVoiceScheme( "beevoicemessage" );

constexpr int c_sha256Bytes = 32;

/** @brief The scheme of link, lower case, without its colon; empty when it has none (a single letter before the colon is a drive). */
QString schemeOf( const QString& link )
{
  static const QRegularExpression scheme_pattern( QStringLiteral( "^([A-Za-z][A-Za-z0-9+.-]+):" ) );
  const QRegularExpressionMatch match = scheme_pattern.match( link );
  return match.hasMatch() ? match.captured( 1 ).toLower() : QString();
}

/** @brief True when text begins with two separators, whichever way they lean: another computer, a device or a long path. */
bool startsWithTwoSeparators( const QString& text )
{
  return text.size() >= 2 && ( text.at( 0 ) == QLatin1Char( '/' ) || text.at( 0 ) == QLatin1Char( '\\' ) )
         && ( text.at( 1 ) == QLatin1Char( '/' ) || text.at( 1 ) == QLatin1Char( '\\' ) );
}

/**
 * @brief path cleaned, or empty when it would leave this computer.
 *
 * **Never two separators at the start**, before or after cleaning: on
 * Windows even exists() on `//host/share` sends the person's credentials
 * to host. Whatever the spelling, a local path never begins so.
 */
QString localResult( const QString& path )
{
  if( startsWithTwoSeparators( path ) )
    return QString();
  const QString cleaned = QDir::cleanPath( QDir::fromNativeSeparators( path ) );
  return startsWithTwoSeparators( cleaned ) ? QString() : cleaned;
}

} // namespace

ChatArchiveLink::Kind ChatArchiveLink::classify( const QString& link )
{
  const QString trimmed = link.trimmed();
  if( isNetworkPath( trimmed ) )
    return Kind::NetworkPath;
  if( isBareAbsolutePath( trimmed ) )
    return Kind::LocalFile;

  const QString scheme = schemeOf( trimmed );
  if( scheme == QLatin1StringView( "http" ) || scheme == QLatin1StringView( "https" ) || scheme == QLatin1StringView( "mailto" )
      || scheme == QLatin1StringView( "ftp" ) )
    return Kind::External;
  if( scheme == c_fileScheme )
    return localPath( trimmed ).isEmpty() ? Kind::None : Kind::LocalFile;
  if( scheme == c_folderScheme )
    return localPath( trimmed ).isEmpty() ? Kind::None : Kind::Folder;
  if( scheme == ChatArchiveMarkup::c_voiceScheme )
    return voiceHash( trimmed ).isEmpty() ? Kind::None : Kind::Voice;
  if( scheme == c_oldVoiceScheme )
    return Kind::MissingVoice;
  return Kind::None;
}

bool ChatArchiveLink::isBareAbsolutePath( const QString& text )
{
  if( text.startsWith( QLatin1Char( '/' ) ) || text.startsWith( QLatin1StringView( "\\\\" ) ) )
    return true;
  return text.size() >= 3 && text.at( 0 ).isLetter() && text.at( 0 ).unicode() < 128 && text.at( 1 ) == QLatin1Char( ':' )
         && ( text.at( 2 ) == QLatin1Char( '/' ) || text.at( 2 ) == QLatin1Char( '\\' ) );
}

bool ChatArchiveLink::isNetworkPath( const QString& link )
{
  const auto starts_with_two_separators = startsWithTwoSeparators;
  const QString trimmed = link.trimmed();
  if( starts_with_two_separators( trimmed ) ) // \\host, //host, \\?\UNC\, \\.\ -- whichever way the slashes lean
    return true;

  const QString scheme = schemeOf( trimmed );
  if( scheme == QLatin1StringView( "smb" ) || scheme == QLatin1StringView( "cifs" ) || scheme == QLatin1StringView( "afp" )
      || scheme == QLatin1StringView( "nfs" ) )
    return true;
  if( scheme != c_fileScheme && scheme != c_folderScheme && scheme != c_oldVoiceScheme )
    return false;

  const QString rest = QUrl::fromPercentEncoding( trimmed.mid( scheme.size() + 1 ).toUtf8() );
  if( rest.startsWith( QLatin1StringView( "///" ) ) ) // an empty authority: what follows is the path
    return starts_with_two_separators( rest.mid( 2 ) );
  if( !starts_with_two_separators( rest ) )
    return false;
  // "file://host/share": an authority, unless it is this computer.
  const QString authority = rest.mid( 2 ).section( QRegularExpression( QStringLiteral( "[/\\\\]" ) ), 0, 0 );
  return !authority.isEmpty() && authority.compare( QLatin1StringView( "localhost" ), Qt::CaseInsensitive ) != 0;
}

QString ChatArchiveLink::networkHost( const QString& link )
{
  if( !isNetworkPath( link ) )
    return QString();
  QString rest = link.trimmed();
  const QString scheme = schemeOf( rest );
  if( !scheme.isEmpty() )
    rest = QUrl::fromPercentEncoding( rest.mid( scheme.size() + 1 ).toUtf8() );
  rest.replace( QLatin1Char( '\\' ), QLatin1Char( '/' ) );
  while( rest.startsWith( QLatin1Char( '/' ) ) )
    rest.remove( 0, 1 );
  if( rest.startsWith( QLatin1StringView( "?/UNC/" ), Qt::CaseInsensitive ) || rest.startsWith( QLatin1StringView( "./UNC/" ), Qt::CaseInsensitive ) )
    rest.remove( 0, 6 );
  else if( rest.startsWith( QLatin1StringView( "?/" ) ) || rest.startsWith( QLatin1StringView( "./" ) ) )
    return QStringLiteral( "." ); // a device or a long path of this computer
  const QString host = rest.section( QLatin1Char( '/' ), 0, 0 );
  return host.isEmpty() ? QStringLiteral( "." ) : host;
}

QString ChatArchiveLink::localPath( const QString& link )
{
  const QString trimmed = link.trimmed();
  if( isBareAbsolutePath( trimmed ) )
    return localResult( trimmed );

  const QString scheme = schemeOf( trimmed );
  if( scheme != c_fileScheme && scheme != c_folderScheme && scheme != c_oldVoiceScheme )
    return QString();

  // **Decoded first, as isNetworkPath() does**: one order in both, or
  // "file:/%2F%2Fhost/x" would pass isNetworkPath() as local and come out
  // of here as "//host/x".
  QString path = QUrl::fromPercentEncoding( trimmed.mid( scheme.size() + 1 ).toUtf8() );
  // "file:///srv/x", "beevoicemessage:/srv/x", "file:///C:/x": a URL's
  // empty authority goes, or "localhost" (this computer, as
  // isNetworkPath() says), then the slash a drive letter gets.
  if( path.startsWith( QLatin1StringView( "///" ) ) )
    path.remove( 0, 2 );
  else if( path.startsWith( QLatin1StringView( "//localhost/" ), Qt::CaseInsensitive ) )
    path.remove( 0, 11 );
  if( path.size() >= 3 && path.at( 0 ) == QLatin1Char( '/' ) && path.at( 1 ).isLetter() && path.at( 2 ) == QLatin1Char( ':' ) )
    path.remove( 0, 1 );
  if( !isBareAbsolutePath( path ) )
    return QString();
  return localResult( path );
}

QString ChatArchiveLink::voiceLink( const QByteArray& content_hash )
{
  return ChatArchiveMarkup::c_voiceScheme + QLatin1Char( ':' ) + QString::fromLatin1( content_hash.toHex() );
}

QByteArray ChatArchiveLink::voiceHash( const QString& link )
{
  const QString trimmed = link.trimmed();
  if( schemeOf( trimmed ) != ChatArchiveMarkup::c_voiceScheme )
    return QByteArray();
  const QString hex = trimmed.mid( ChatArchiveMarkup::c_voiceScheme.size() + 1 );
  static const QRegularExpression hex_pattern( QStringLiteral( "^[0-9a-fA-F]{64}$" ) );
  if( !hex_pattern.match( hex ).hasMatch() )
    return QByteArray();
  const QByteArray hash = QByteArray::fromHex( hex.toLatin1() );
  return hash.size() == c_sha256Bytes ? hash : QByteArray();
}
