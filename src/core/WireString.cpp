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

#include "WireString.h"

#include "Log.h"

#include <QByteArray>
#include <QDataStream>
#include <QHostAddress>
#include <QStringDecoder>

namespace
{

constexpr quint8 c_noAddress = 0;
constexpr quint8 c_ipv4 = 4;
constexpr quint8 c_ipv6 = 6;
constexpr int c_ipv6Bytes = 16;

/** text's UTF-8 bytes, cut before the character that would pass max_bytes. */
QByteArray utf8Within( const QString& text, qsizetype max_bytes )
{
  QByteArray bytes = text.toUtf8();
  if( bytes.size() <= max_bytes )
    return bytes;

  qsizetype cut = max_bytes;
  while( cut > 0 && ( static_cast<quint8>( bytes.at( cut ) ) & 0xC0 ) == 0x80 )
    --cut; // a continuation byte: the character it belongs to started earlier
  qCWarning( lcCore ) << "WireString: a field of" << bytes.size() << "UTF-8 bytes was cut to" << cut;
  bytes.truncate( cut );
  return bytes;
}

QString decoded( const QByteArray& bytes )
{
  QStringDecoder decoder( QStringConverter::Utf8, QStringConverter::Flag::Stateless | QStringConverter::Flag::ConvertInitialBom );
  return decoder.decode( bytes );
}

/** Reads size raw bytes into a QString; empty and the status set when fewer are left. */
QString readUtf8( QDataStream& stream, qsizetype size )
{
  if( stream.status() != QDataStream::Ok || size == 0 )
    return QString();
  QByteArray bytes( size, Qt::Uninitialized );
  if( stream.readRawData( bytes.data(), static_cast<int>( size ) ) != size )
  {
    stream.setStatus( QDataStream::ReadPastEnd );
    return QString();
  }
  return decoded( bytes );
}

} // anonymous namespace

void WireString::writeId( QDataStream& stream, const QString& text )
{
  const QByteArray bytes = utf8Within( text, c_maxIdBytes );
  stream << static_cast<quint8>( bytes.size() );
  stream.writeRawData( bytes.constData(), static_cast<int>( bytes.size() ) );
}

QString WireString::readId( QDataStream& stream )
{
  quint8 size = 0;
  stream >> size;
  return readUtf8( stream, size );
}

void WireString::writeName( QDataStream& stream, const QString& text )
{
  const QByteArray bytes = utf8Within( text, c_maxNameBytes );
  stream << static_cast<quint16>( bytes.size() );
  stream.writeRawData( bytes.constData(), static_cast<int>( bytes.size() ) );
}

QString WireString::readName( QDataStream& stream )
{
  quint16 size = 0;
  stream >> size;
  return readUtf8( stream, size );
}

void WireString::writeAddress( QDataStream& stream, const QHostAddress& address )
{
  bool is_ipv4 = false;
  const quint32 ipv4 = address.toIPv4Address( &is_ipv4 );
  if( is_ipv4 && address.protocol() == QAbstractSocket::IPv4Protocol )
  {
    stream << c_ipv4 << ipv4;
    return;
  }
  if( address.protocol() == QAbstractSocket::IPv6Protocol )
  {
    const Q_IPV6ADDR ipv6 = address.toIPv6Address();
    stream << c_ipv6;
    stream.writeRawData( reinterpret_cast<const char*>( ipv6.c ), c_ipv6Bytes );
    writeId( stream, address.scopeId() );
    return;
  }
  stream << c_noAddress;
}

QHostAddress WireString::readAddress( QDataStream& stream )
{
  quint8 protocol = c_noAddress;
  stream >> protocol;
  if( stream.status() != QDataStream::Ok || protocol == c_noAddress )
    return QHostAddress();

  if( protocol == c_ipv4 )
  {
    quint32 ipv4 = 0;
    stream >> ipv4;
    return stream.status() == QDataStream::Ok ? QHostAddress( ipv4 ) : QHostAddress();
  }

  if( protocol == c_ipv6 )
  {
    Q_IPV6ADDR ipv6;
    if( stream.readRawData( reinterpret_cast<char*>( ipv6.c ), c_ipv6Bytes ) != c_ipv6Bytes )
    {
      stream.setStatus( QDataStream::ReadPastEnd );
      return QHostAddress();
    }
    const QString scope = readId( stream );
    if( stream.status() != QDataStream::Ok )
      return QHostAddress();
    QHostAddress address( ipv6 );
    address.setScopeId( scope );
    return address;
  }

  // A protocol a later version adds: its length byte, then its bytes, skipped.
  quint8 size = 0;
  stream >> size;
  if( stream.status() != QDataStream::Ok || stream.skipRawData( size ) != size )
    stream.setStatus( QDataStream::ReadPastEnd );
  return QHostAddress();
}
