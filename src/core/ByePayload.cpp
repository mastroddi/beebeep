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


#include "ByePayload.h"
#include "SignedPayloadLayout.h"
#include "SigningIdentity.h"
#include "SigningLabels.h"

#include <QDataStream>
#include <QIODevice>

namespace
{

/** Format revision: fields are only ever appended. */
constexpr quint8 c_formatVersion = 1;
constexpr quint8 c_oldestReadableVersion = 1;

constexpr qsizetype c_signatureSize = 64;
constexpr int c_idSize = 32;

} // anonymous namespace

ByePayload::ByePayload( quint64 counter ) noexcept
 : m_counter( counter )
{
}

bool ByePayload::sign( const SigningIdentity& id_key )
{
  if( !id_key.isValid() )
    return false;

  m_id = id_key.publicKey();
  const QByteArray signed_bytes = SignedPayloadLayout::signedBytes( c_formatVersion, fieldBytes() );
  QByteArray signature;
  if( !id_key.sign( SigningLabels::c_bye, signed_bytes, signature ) )
    return false;

  m_signature = signature;
  m_signedBytes = signed_bytes;
  return true;
}

bool ByePayload::verify() const
{
  if( m_signedBytes.isEmpty() )
    return false;
  return SigningIdentity::verify( m_id, SigningLabels::c_bye, m_signedBytes, m_signature );
}

bool ByePayload::isWellFormed() const noexcept
{
  return m_id.size() == c_idSize && m_signature.size() == c_signatureSize;
}

QByteArray ByePayload::fieldBytes() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream.writeRawData( m_id.constData(), static_cast<int>( m_id.size() ) );
  stream << m_counter;
  return bytes;
}

QByteArray ByePayload::toByteArray() const
{
  return SignedPayloadLayout::assemble( c_formatVersion, m_signature, fieldBytes() );
}

ByePayload ByePayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  quint8 version = 0;
  QByteArray signature;
  QByteArray fields;
  if( !SignedPayloadLayout::split( bytes, version, signature, fields ) || version < c_oldestReadableVersion )
    return ByePayload();

  QDataStream stream( fields );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  ByePayload payload;
  payload.m_id.resize( c_idSize );
  if( stream.readRawData( payload.m_id.data(), c_idSize ) != c_idSize )
    return ByePayload();
  stream >> payload.m_counter;
  if( stream.status() != QDataStream::Ok )
    return ByePayload();

  payload.m_signature = signature;
  payload.m_signedBytes = SignedPayloadLayout::signedBytes( version, fields );

  if( ok != nullptr )
    *ok = true;
  return payload;
}
