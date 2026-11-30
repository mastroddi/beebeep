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


#include "SignedPayloadLayout.h"

#include <QDataStream>
#include <QIODevice>

namespace SignedPayloadLayout
{

QByteArray signedBytes( quint8 format_version, const QByteArray& fields )
{
  QByteArray bytes;
  bytes.reserve( 1 + fields.size() );
  bytes.append( static_cast<char>( format_version ) );
  bytes.append( fields );
  return bytes;
}

QByteArray assemble( quint8 format_version, const QByteArray& signature, const QByteArray& fields )
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream << format_version << signature;
  bytes.append( fields );
  return bytes;
}

bool split( const QByteArray& bytes, quint8& format_version, QByteArray& signature, QByteArray& fields )
{
  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  stream >> version;
  if( stream.status() != QDataStream::Ok || !nextLengthFits( stream ) )
    return false;

  QByteArray read_signature;
  stream >> read_signature;
  if( stream.status() != QDataStream::Ok )
    return false;

  format_version = version;
  signature = read_signature;
  fields = bytes.mid( stream.device()->pos() );
  return true;
}

bool nextLengthFits( QDataStream& stream )
{
  constexpr quint32 c_nullLength = 0xFFFFFFFF;
  QIODevice* const device = stream.device();
  const QByteArray prefix = device->peek( sizeof( quint32 ) );
  if( prefix.size() != sizeof( quint32 ) )
    return false;

  const quint32 length = ( static_cast<quint32>( static_cast<quint8>( prefix.at( 0 ) ) ) << 24 )
                         | ( static_cast<quint32>( static_cast<quint8>( prefix.at( 1 ) ) ) << 16 )
                         | ( static_cast<quint32>( static_cast<quint8>( prefix.at( 2 ) ) ) << 8 )
                         | static_cast<quint32>( static_cast<quint8>( prefix.at( 3 ) ) );
  return length == c_nullLength || length <= static_cast<quint64>( device->bytesAvailable() ) - sizeof( quint32 );
}

} // namespace SignedPayloadLayout
