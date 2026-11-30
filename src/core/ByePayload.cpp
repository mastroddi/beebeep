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

} // anonymous namespace

ByePayload::ByePayload( const QUuid& uuid, quint64 counter ) noexcept
 : m_uuid( uuid ),
   m_counter( counter )
{
}

bool ByePayload::sign( const SigningIdentity& signing_identity )
{
  if( !signing_identity.isValid() )
    return false;

  const QByteArray signed_bytes = SignedPayloadLayout::signedBytes( c_formatVersion, fieldBytes() );
  QByteArray signature;
  if( !signing_identity.sign( SigningLabels::c_bye, signed_bytes, signature ) )
    return false;

  m_signature = signature;
  m_signedBytes = signed_bytes;
  return true;
}

bool ByePayload::verify( const QByteArray& signing_public_key ) const
{
  if( m_signedBytes.isEmpty() )
    return false;
  return SigningIdentity::verify( signing_public_key, SigningLabels::c_bye, m_signedBytes, m_signature );
}

bool ByePayload::isWellFormed() const noexcept
{
  return !m_uuid.isNull() && m_signature.size() == c_signatureSize;
}

QByteArray ByePayload::fieldBytes() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream << m_uuid << m_counter;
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
  stream >> payload.m_uuid >> payload.m_counter;
  if( stream.status() != QDataStream::Ok )
    return ByePayload();

  payload.m_signature = signature;
  payload.m_signedBytes = SignedPayloadLayout::signedBytes( version, fields );

  if( ok != nullptr )
    *ok = true;
  return payload;
}
