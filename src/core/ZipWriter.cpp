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


#include "ZipWriter.h"
#include "Log.h"

#include <QDateTime>
#include <QIODevice>
#include <QStringList>
#include <QtEndian>

#include <algorithm>
#include <array>
#include <limits>
#include <utility>

namespace
{
constexpr quint32 c_localHeaderSignature = 0x04034b50;
constexpr quint32 c_centralHeaderSignature = 0x02014b50;
constexpr quint32 c_endOfCentralDirectorySignature = 0x06054b50;
constexpr quint16 c_versionNeeded = 20;     // 2.0: deflate
constexpr quint16 c_flagUtf8Names = 0x0800; // general purpose bit 11
constexpr quint16 c_methodStored = 0;
constexpr quint16 c_methodDeflated = 8;
constexpr qsizetype c_qCompressFrontBytes = 4 + 2; // the uncompressed size, big-endian, then the zlib header
constexpr qsizetype c_qCompressBackBytes = 4;      // the Adler-32
constexpr quint64 c_maxOffset = std::numeric_limits<quint32>::max();
constexpr qsizetype c_maxEntries = std::numeric_limits<quint16>::max();

constexpr std::array<quint32, 256> makeCrcTable() noexcept
{
  std::array<quint32, 256> table{};
  for( quint32 index = 0; index < 256; ++index )
  {
    quint32 value = index;
    for( int bit = 0; bit < 8; ++bit )
      value = ( value & 1u ) ? ( 0xEDB88320u ^ ( value >> 1 ) ) : ( value >> 1 );
    table[ index ] = value;
  }
  return table;
}

constexpr std::array<quint32, 256> c_crcTable = makeCrcTable();

void appendLe16( QByteArray& out, quint16 value )
{
  const quint16 le = qToLittleEndian( value );
  out.append( reinterpret_cast<const char*>( &le ), 2 );
}

void appendLe32( QByteArray& out, quint32 value )
{
  const quint32 le = qToLittleEndian( value );
  out.append( reinterpret_cast<const char*>( &le ), 4 );
}

// The MS-DOS date and time a zip entry carries: two-second steps, years from 1980.
std::pair<quint16, quint16> dosDateTime( const QDateTime& time )
{
  const QDateTime local = time.toLocalTime();
  const QDate date = local.date();
  const QTime clock = local.time();
  if( !date.isValid() || date.year() < 1980 )
    return { static_cast<quint16>( ( 1 << 5 ) | 1 ), 0 }; // 1980-01-01 00:00
  const int year = std::min( date.year(), 2107 ) - 1980;
  const quint16 dos_date = static_cast<quint16>( ( year << 9 ) | ( date.month() << 5 ) | date.day() );
  const quint16 dos_time = static_cast<quint16>( ( clock.hour() << 11 ) | ( clock.minute() << 5 ) | ( clock.second() / 2 ) );
  return { dos_date, dos_time };
}

struct WrittenEntry
{
  QByteArray name;
  quint16 method{ c_methodStored };
  quint32 crc{ 0 };
  quint32 compressedSize{ 0 };
  quint32 size{ 0 };
  quint32 offset{ 0 };
};
}

quint32 ZipWriter::crc32( const QByteArray& bytes ) noexcept
{
  quint32 crc = 0xFFFFFFFFu;
  for( const char byte : bytes )
    crc = c_crcTable[ ( crc ^ static_cast<quint8>( byte ) ) & 0xFFu ] ^ ( crc >> 8 );
  return crc ^ 0xFFFFFFFFu;
}

bool ZipWriter::isEntryName( const QString& name )
{
  if( name.isEmpty() || name.startsWith( QLatin1Char( '/' ) ) || name.contains( QLatin1Char( '\\' ) ) || name.contains( QLatin1Char( ':' ) ) )
    return false;
  const QStringList parts = name.split( QLatin1Char( '/' ) );
  return std::none_of( parts.cbegin(), parts.cend(), []( const QString& part ) { return part.isEmpty() || part == QLatin1String( ".." ) || part == QLatin1String( "." ); } );
}

bool ZipWriter::write( QIODevice& device, const QList<QPair<QString, QByteArray>>& entries, const QDateTime& time )
{
  if( entries.size() > c_maxEntries )
  {
    qCWarning( lcCore ) << "ZipWriter refused" << entries.size() << "entries -- more than a zip without zip64 holds";
    return false;
  }

  const auto [ dos_date, dos_time ] = dosDateTime( time );
  QList<WrittenEntry> written;
  written.reserve( entries.size() );
  quint64 offset = 0;

  for( const auto& [ name, bytes ] : entries )
  {
    if( !isEntryName( name ) )
    {
      qCWarning( lcCore ) << "ZipWriter refused the entry name" << name;
      return false;
    }

    WrittenEntry entry;
    entry.name = name.toUtf8();
    entry.crc = crc32( bytes );
    entry.size = static_cast<quint32>( bytes.size() );

    QByteArray data = bytes;
    if( !bytes.isEmpty() )
    {
      const QByteArray compressed = qCompress( bytes );
      const qsizetype raw_size = compressed.size() - c_qCompressFrontBytes - c_qCompressBackBytes;
      if( raw_size > 0 && raw_size < bytes.size() )
      {
        data = compressed.mid( c_qCompressFrontBytes, raw_size );
        entry.method = c_methodDeflated;
      }
    }
    entry.compressedSize = static_cast<quint32>( data.size() );

    if( static_cast<quint64>( bytes.size() ) > c_maxOffset || offset + 30 + entry.name.size() + data.size() > c_maxOffset )
    {
      qCWarning( lcCore ) << "ZipWriter refused" << name << "-- the archive would pass 4 GiB";
      return false;
    }
    entry.offset = static_cast<quint32>( offset );

    QByteArray header;
    appendLe32( header, c_localHeaderSignature );
    appendLe16( header, c_versionNeeded );
    appendLe16( header, c_flagUtf8Names );
    appendLe16( header, entry.method );
    appendLe16( header, dos_time );
    appendLe16( header, dos_date );
    appendLe32( header, entry.crc );
    appendLe32( header, entry.compressedSize );
    appendLe32( header, entry.size );
    appendLe16( header, static_cast<quint16>( entry.name.size() ) );
    appendLe16( header, 0 ); // no extra field
    header.append( entry.name );

    if( device.write( header ) != header.size() || device.write( data ) != data.size() )
    {
      qCWarning( lcCore ) << "ZipWriter could not write" << name << ":" << device.errorString();
      return false;
    }
    offset += static_cast<quint64>( header.size() + data.size() );
    written.append( entry );
  }

  QByteArray central;
  for( const WrittenEntry& entry : std::as_const( written ) )
  {
    appendLe32( central, c_centralHeaderSignature );
    appendLe16( central, c_versionNeeded ); // made by: MS-DOS, 2.0
    appendLe16( central, c_versionNeeded );
    appendLe16( central, c_flagUtf8Names );
    appendLe16( central, entry.method );
    appendLe16( central, dos_time );
    appendLe16( central, dos_date );
    appendLe32( central, entry.crc );
    appendLe32( central, entry.compressedSize );
    appendLe32( central, entry.size );
    appendLe16( central, static_cast<quint16>( entry.name.size() ) );
    appendLe16( central, 0 ); // extra field
    appendLe16( central, 0 ); // comment
    appendLe16( central, 0 ); // disk
    appendLe16( central, 0 ); // internal attributes
    appendLe32( central, 0 ); // external attributes
    appendLe32( central, entry.offset );
    central.append( entry.name );
  }
  if( offset + central.size() > c_maxOffset )
  {
    qCWarning( lcCore ) << "ZipWriter refused the archive -- its directory would pass 4 GiB";
    return false;
  }

  QByteArray end;
  appendLe32( end, c_endOfCentralDirectorySignature );
  appendLe16( end, 0 ); // this disk
  appendLe16( end, 0 ); // the directory's disk
  appendLe16( end, static_cast<quint16>( written.size() ) );
  appendLe16( end, static_cast<quint16>( written.size() ) );
  appendLe32( end, static_cast<quint32>( central.size() ) );
  appendLe32( end, static_cast<quint32>( offset ) );
  appendLe16( end, 0 ); // comment

  if( device.write( central ) != central.size() || device.write( end ) != end.size() )
  {
    qCWarning( lcCore ) << "ZipWriter could not write the directory:" << device.errorString();
    return false;
  }
  return true;
}
