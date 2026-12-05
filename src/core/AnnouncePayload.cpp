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



#include "AnnouncePayload.h"
#include "CircleToken.h"
#include "SignedPayloadLayout.h"
#include "SigningIdentity.h"
#include "SigningLabels.h"

#include <QDataStream>
#include <QIODevice>

#include <algorithm>

namespace
{

/** Format revision: fields are only ever appended, and every reader reads what it knows. */
constexpr quint8 c_formatVersion = 1;
constexpr quint8 c_oldestReadableVersion = 1;

/** Two bytes before the port, zero on the wire: they put the port where BeeBEEP 5.9.2 reads it. */
constexpr quint16 c_reserved = 0;

constexpr quint8 c_flagNewHere = 0x01;
constexpr quint8 c_flagRelay = 0x02;

constexpr qsizetype c_signatureSize = 64;

static_assert( AnnouncePayload::c_maxCircleTokens == CircleToken::c_maxCount, "an Announce carries a token for every circle announced" );

} // anonymous namespace

bool AnnouncePayload::isNewHere() const noexcept
{
  return ( m_flags & c_flagNewHere ) != 0;
}

void AnnouncePayload::setNewHere( bool new_here ) noexcept
{
  invalidateSignature();
  m_flags = new_here ? static_cast<quint8>( m_flags | c_flagNewHere ) : static_cast<quint8>( m_flags & ~c_flagNewHere );
}

bool AnnouncePayload::isRelay() const noexcept
{
  return ( m_flags & c_flagRelay ) != 0;
}

void AnnouncePayload::setRelay( bool relay ) noexcept
{
  invalidateSignature();
  m_flags = relay ? static_cast<quint8>( m_flags | c_flagRelay ) : static_cast<quint8>( m_flags & ~c_flagRelay );
}

void AnnouncePayload::invalidateSignature() noexcept
{
  m_signature.clear();
  m_signedBytes.clear();
}

bool AnnouncePayload::sign( const SigningIdentity& id_key )
{
  if( !id_key.isValid() )
    return false;

  invalidateSignature();
  m_id = id_key.publicKey();
  const QByteArray signed_bytes = SignedPayloadLayout::signedBytes( c_formatVersion, fieldBytes() );
  QByteArray signature;
  if( !id_key.sign( SigningLabels::c_announce, signed_bytes, signature ) )
    return false;

  m_signature = signature;
  m_signedBytes = signed_bytes;
  return true;
}

bool AnnouncePayload::verify() const
{
  if( m_signedBytes.isEmpty() )
    return false;
  return SigningIdentity::verify( m_id, SigningLabels::c_announce, m_signedBytes, m_signature );
}

bool AnnouncePayload::isWellFormed() const noexcept
{
  return m_id.size() == c_idSize && m_listenPort != 0 && m_signature.size() == c_signatureSize;
}

QByteArray AnnouncePayload::fieldBytes() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  // **The fixed-size fields first, the port at the same place for good**:
  // BeeBEEP 5.9.2 reads the port of an Open Announce at datagram offset 96
  // (16 bytes after the signature) and nothing else of it.
  const qsizetype count = std::min<qsizetype>( m_circleTokens.size(), c_maxCircleTokens );
  stream << m_counter << m_validitySecs << m_flags << static_cast<quint8>( count ) << c_reserved << m_listenPort;
  const QByteArray id = m_id.leftJustified( c_idSize, '\0', true ); // zeros before sign() names it: the layout stays fixed
  stream.writeRawData( id.constData(), c_idSize );
  for( qsizetype i = 0; i < count; ++i )
    stream.writeRawData( m_circleTokens.at( i ).constData(), static_cast<int>( m_circleTokens.at( i ).size() ) );
  return bytes;
}

QByteArray AnnouncePayload::toByteArray() const
{
  return SignedPayloadLayout::assemble( c_formatVersion, m_signature, fieldBytes() );
}

AnnouncePayload AnnouncePayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  quint8 version = 0;
  QByteArray signature;
  QByteArray fields;
  if( !SignedPayloadLayout::split( bytes, version, signature, fields ) || version < c_oldestReadableVersion )
    return AnnouncePayload();

  QDataStream stream( fields );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  AnnouncePayload payload;
  quint8 token_count = 0;
  quint16 reserved = 0; // written as zero, never read for a meaning
  stream >> payload.m_counter >> payload.m_validitySecs >> payload.m_flags >> token_count >> reserved >> payload.m_listenPort;
  if( stream.status() != QDataStream::Ok )
    return AnnouncePayload();
  payload.m_id.resize( c_idSize );
  if( stream.readRawData( payload.m_id.data(), c_idSize ) != c_idSize )
    return AnnouncePayload();
  for( int i = 0; i < token_count; ++i )
  {
    QByteArray token( CircleToken::c_size, Qt::Uninitialized );
    if( stream.readRawData( token.data(), CircleToken::c_size ) != CircleToken::c_size )
      return AnnouncePayload();
    payload.m_circleTokens.append( token );
  }

  payload.m_signature = signature;
  payload.m_signedBytes = SignedPayloadLayout::signedBytes( version, fields );

  if( ok != nullptr )
    *ok = true;
  return payload;
}
