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



#include "MiniAppBundle.h"
#include "PluginManifestFile.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>

namespace
{

// The one table of what a bundle may carry and how it is served: nothing is ever served as something a browser would sniff.
struct MimeEntry
{
  const char* extension;
  const char* mimeType;
};

constexpr MimeEntry c_mimeTypes[] = {
  { "html", "text/html; charset=utf-8" },
  { "js", "text/javascript; charset=utf-8" },
  { "mjs", "text/javascript; charset=utf-8" },
  { "css", "text/css; charset=utf-8" },
  { "json", "application/json" },
  { "svg", "image/svg+xml" },
  { "png", "image/png" },
  { "jpg", "image/jpeg" },
  { "jpeg", "image/jpeg" },
  { "webp", "image/webp" },
  { "woff2", "font/woff2" },
  { "txt", "text/plain; charset=utf-8" }
};

constexpr int c_maxPathChars = 255;

} // anonymous namespace

const QString MiniAppBundle::c_sdkFileName = QStringLiteral( "beebeep.js" );

QByteArray MiniAppBundle::mimeTypeFor( const QString& path )
{
  const qsizetype dot = path.lastIndexOf( QLatin1Char( '.' ) );
  if( dot < 0 || path.indexOf( QLatin1Char( '/' ), dot ) >= 0 )
    return QByteArray();
  const QString extension = path.mid( dot + 1 ).toLower();
  for( const MimeEntry& entry : c_mimeTypes )
  {
    if( extension == QLatin1String( entry.extension ) )
      return QByteArray( entry.mimeType );
  }
  return QByteArray();
}

bool MiniAppBundle::isBundlePath( const QString& path )
{
  if( path.isEmpty() || path.size() > c_maxPathChars || path.startsWith( QLatin1Char( '/' ) ) )
    return false;
  for( const QChar character : path )
  {
    if( character.unicode() < 0x20 || character == QLatin1Char( '\\' ) || character == QLatin1Char( ':' ) || character.unicode() == 0x7f )
      return false;
  }
  const QStringList segments = path.split( QLatin1Char( '/' ) );
  return std::none_of( segments.cbegin(), segments.cend(), []( const QString& segment )
  {
    return segment.isEmpty() || segment == QLatin1String( "." ) || segment == QLatin1String( ".." );
  } );
}

bool MiniAppBundle::isBeeBeepsOwn( const QString& path )
{
  return path.compare( c_sdkFileName, Qt::CaseInsensitive ) == 0 || path.compare( PluginManifestFile::c_fileName, Qt::CaseInsensitive ) == 0
         || path.compare( PluginManifestFile::c_fileName + QStringLiteral( ".sig" ), Qt::CaseInsensitive ) == 0;
}

MiniAppBundle MiniAppBundle::load( const QString& folder, const QString& entry, const QHash<QString, QByteArray>& expected_sha256, qint64 max_bytes, QString* error )
{
  QString why;
  MiniAppBundle bundle;
  const auto fail = [ &why, error ]() -> MiniAppBundle
  {
    if( error )
      *error = why;
    return MiniAppBundle();
  };

  if( expected_sha256.isEmpty() || expected_sha256.size() > c_maxFiles )
  {
    why = QStringLiteral( "a bundle holds 1 to %1 files" ).arg( c_maxFiles );
    return fail();
  }
  if( !expected_sha256.contains( entry ) || !entry.toLower().endsWith( QLatin1String( ".html" ) ) )
  {
    why = QStringLiteral( "the entry page %1 is not one of the bundle's .html files" ).arg( entry );
    return fail();
  }
  const QDir dir( folder );
  for( auto it = expected_sha256.cbegin(); it != expected_sha256.cend(); ++it )
  {
    const QString& path = it.key();
    if( isBeeBeepsOwn( path ) )
    {
      why = QStringLiteral( "%1 is BeeBEEP's own: a bundle may not ship it" ).arg( path );
      return fail();
    }
    if( !isBundlePath( path ) || mimeTypeFor( path ).isEmpty() )
    {
      why = QStringLiteral( "%1 is not a path or a type a bundle may carry" ).arg( path );
      return fail();
    }
    QFile file( dir.filePath( path ) );
    if( !file.open( QIODevice::ReadOnly ) )
    {
      why = QStringLiteral( "%1 is missing" ).arg( path );
      return fail();
    }
    if( file.size() > max_bytes - bundle.m_totalBytes )
    {
      why = QStringLiteral( "the bundle is over %1 bytes" ).arg( max_bytes );
      return fail();
    }
    // **Deliberately read to the file's own size, plus one byte that shows it grew**: a read capped at the room left
    // allocates that whole room, and the bytes are kept for the session -- each small file of a 16 MiB bundle held
    // twice that, more than a gigabyte for a game of eighty files.
    const QByteArray bytes = file.read( file.size() + 1 );
    if( bytes.size() > max_bytes - bundle.m_totalBytes ) // grew since size() was read
    {
      why = QStringLiteral( "the bundle is over %1 bytes" ).arg( max_bytes );
      return fail();
    }
    if( QCryptographicHash::hash( bytes, QCryptographicHash::Sha256 ) != it.value() )
    {
      why = QStringLiteral( "%1 does not match its SHA-256" ).arg( path );
      return fail();
    }
    bundle.m_totalBytes += bytes.size();
    bundle.m_files.insert( path, bytes );
  }
  bundle.m_entry = entry;
  return bundle;
}

const QByteArray* MiniAppBundle::file( const QString& path ) const
{
  const auto it = m_files.constFind( path );
  return it == m_files.constEnd() ? nullptr : &it.value();
}
