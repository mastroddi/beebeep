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


#include "MiniAppArchive.h"
#include "BoundedInflate.h"
#include "MiniAppBundle.h"
#include "MiniAppManifest.h"

#include <QDataStream>
#include <QtEndian>
#include <QDir>
#include <QFile>
#include <QSet>

namespace
{
const QByteArray c_magic = QByteArrayLiteral( "BEEBUNDLE" );
// A decode bound, not a policy: a manifest or a path is small, and what a person could write by hand fits.
constexpr qint64 c_maxManifestBytes = 1024 * 1024;
constexpr qint64 c_maxPathBytes = 1024;
constexpr qint64 c_zlibHeaderBytes = 4; // qCompress()'s own: the uncompressed size, big-endian
}

QByteArray MiniAppArchive::pack( const QByteArray& manifest, const QByteArray& signature, const QList<QPair<QString, QByteArray>>& files )
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.writeRawData( c_magic.constData(), static_cast<int>( c_magic.size() ) );
  stream << c_formatVersion << manifest << signature << static_cast<quint32>( files.size() );
  QByteArray joined;
  for( const auto& [ path, content ] : files )
  {
    stream << path.toUtf8() << static_cast<quint32>( content.size() );
    joined += content;
  }
  stream << qCompress( joined, 9 );
  return bytes;
}

QByteArray MiniAppArchive::packFolder( const QString& folder, QString* error )
{
  Q_ASSERT( error );
  error->clear();
  const QDir dir( folder );
  QFile manifest_file( dir.filePath( QStringLiteral( "manifest.json" ) ) );
  if( !manifest_file.open( QIODevice::ReadOnly ) )
  {
    *error = QStringLiteral( "no manifest.json in %1" ).arg( folder );
    return QByteArray();
  }
  const QByteArray manifest_bytes = manifest_file.readAll();
  const MiniAppManifest manifest = MiniAppManifest::fromJson( manifest_bytes, error );
  if( !manifest.isValid() )
    return QByteArray();
  QByteArray signature;
  QFile signature_file( dir.filePath( QStringLiteral( "manifest.json.sig" ) ) );
  if( signature_file.open( QIODevice::ReadOnly ) )
    signature = signature_file.readAll();

  QStringList paths = manifest.files().keys();
  paths.sort();
  QList<QPair<QString, QByteArray>> files;
  for( const QString& path : std::as_const( paths ) )
  {
    QFile file( dir.filePath( path ) );
    if( !file.open( QIODevice::ReadOnly ) )
    {
      *error = QStringLiteral( "%1 is missing" ).arg( path );
      return QByteArray();
    }
    files.append( { path, file.readAll() } );
  }
  return pack( manifest_bytes, signature, files );
}

std::optional<MiniAppArchive::Content> MiniAppArchive::unpack( const QByteArray& bytes, qint64 max_bytes, QString* error )
{
  Q_ASSERT( error );
  error->clear();
  const auto fail = [ error ]( const QString& why ) -> std::optional<Content>
  {
    *error = why;
    return std::nullopt;
  };
  if( !bytes.startsWith( c_magic ) )
    return fail( QStringLiteral( "not a BeeBEEP bundle file" ) );

  QDataStream stream( bytes );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.skipRawData( static_cast<int>( c_magic.size() ) );
  quint8 format = 0;
  Content content;
  quint32 count = 0;
  stream >> format >> content.manifest >> content.signature >> count;
  if( stream.status() != QDataStream::Ok || format == 0 )
    return fail( QStringLiteral( "the bundle file is cut short" ) );
  // The format byte exists so that a newer reader understands an older file, never as a reason for refusing a newer one: a later
  // format only appends, and everything this reader knows is read the same. Format 1, each file compressed alone, came before
  // 6.0.0 and is not read.
  if( format < c_formatVersion )
    return fail( QStringLiteral( "the bundle file is of format %1, which BeeBEEP no longer reads: make it again" ).arg( format ) );
  if( content.manifest.isEmpty() || content.manifest.size() > c_maxManifestBytes || content.signature.size() > 256 )
    return fail( QStringLiteral( "the bundle file's manifest is out of bounds" ) );
  if( count == 0 || count > static_cast<quint32>( MiniAppBundle::c_maxFiles ) )
    return fail( QStringLiteral( "the bundle file lists %1 files" ).arg( count ) );

  // A later command set may carry a file type this build does not know: the
  // reader's answer is then "update BeeBEEP" (MiniAppManifest), not "malformed".
  const bool is_newer_sdk = MiniAppManifest::sdkOf( content.manifest ) > MiniAppManifest::c_supportedSdk;
  QSet<QString> seen;
  QList<QPair<QString, qint64>> listed;
  qint64 total = 0;
  for( quint32 index = 0; index < count; ++index )
  {
    QByteArray raw_path;
    quint32 size = 0;
    stream >> raw_path >> size;
    if( stream.status() != QDataStream::Ok )
      return fail( QStringLiteral( "the bundle file is cut short" ) );
    const QString path = QString::fromUtf8( raw_path );
    if( raw_path.size() > c_maxPathBytes || path.toUtf8() != raw_path || !MiniAppBundle::isBundlePath( path ) || ( !is_newer_sdk && MiniAppBundle::mimeTypeFor( path ).isEmpty() ) )
      return fail( QStringLiteral( "a file of the bundle has a path or a type a bundle may not carry" ) );
    if( seen.contains( path ) )
      return fail( QStringLiteral( "%1 is in the bundle file twice" ).arg( path ) );
    seen.insert( path );
    // The sizes the list claims, added up before the stream is even read: a bomb is refused here, not after it has been unpacked.
    total += size;
    if( total > max_bytes )
      return fail( QStringLiteral( "the bundle is over %1 bytes" ).arg( max_bytes ) );
    listed.append( { path, size } );
  }

  QByteArray packed;
  stream >> packed;
  if( stream.status() != QDataStream::Ok )
    return fail( QStringLiteral( "the bundle file is cut short" ) );
  if( packed.size() < c_zlibHeaderBytes )
    return fail( QStringLiteral( "the bundle file's files are not packed" ) );
  // The size the stream claims must be the list's, already within max_bytes -- and the inflate stops at it whatever the
  // stream holds (BoundedInflate): a claim is only a claim.
  const quint32 claimed = qFromBigEndian<quint32>( reinterpret_cast<const uchar*>( packed.constData() ) );
  if( static_cast<qint64>( claimed ) != total )
    return fail( QStringLiteral( "the bundle file's packed files are not the ones its list says" ) );
  bool inflated = total == 0;
  const QByteArray joined = total == 0 ? QByteArray() : BoundedInflate::inflateQCompressed( packed, total, &inflated );
  if( !inflated || joined.size() != static_cast<qsizetype>( total ) )
    return fail( QStringLiteral( "the bundle file's files cannot be unpacked" ) );
  qsizetype offset = 0;
  for( const auto& [ path, size ] : std::as_const( listed ) )
  {
    content.files.append( { path, joined.mid( offset, static_cast<qsizetype>( size ) ) } );
    offset += static_cast<qsizetype>( size );
  }
  return content;
}
