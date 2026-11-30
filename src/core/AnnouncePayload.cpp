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
#include "WireString.h"
#include "Log.h"
#include "SignedPayloadLayout.h"
#include "SigningIdentity.h"
#include "SigningLabels.h"
#include "TextRules.h"

#include <QDataStream>
#include <QIODevice>

namespace
{

/** Format revision: fields are only ever appended, and every reader reads what it knows. */
constexpr quint8 c_formatVersion = 1;
constexpr quint8 c_oldestReadableVersion = 1;

constexpr quint8 c_flagNewHere = 0x01;

constexpr qsizetype c_keySize = 32;
constexpr qsizetype c_signatureSize = 64;

/** Same null-as-zero convention as every other payload's timestamp. */
constexpr qint64 c_neverModifiedMarker = 0;

[[nodiscard]] qint64 toWire( const QDateTime& date_time ) noexcept
{
  return date_time.isValid() ? date_time.toMSecsSinceEpoch() : c_neverModifiedMarker;
}

[[nodiscard]] QDateTime fromWire( qint64 msecs )
{
  return msecs == c_neverModifiedMarker ? QDateTime() : QDateTime::fromMSecsSinceEpoch( msecs );
}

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

void AnnouncePayload::invalidateSignature() noexcept
{
  m_signature.clear();
  m_signedBytes.clear();
}

bool AnnouncePayload::sign( const SigningIdentity& signing_identity )
{
  if( !signing_identity.isValid() )
    return false;

  invalidateSignature();
  m_signingPublicKey = signing_identity.publicKey();
  const QByteArray signed_bytes = SignedPayloadLayout::signedBytes( c_formatVersion, fieldBytes() );
  QByteArray signature;
  if( !signing_identity.sign( SigningLabels::c_announce, signed_bytes, signature ) )
    return false;

  m_signature = signature;
  m_signedBytes = signed_bytes;
  return true;
}

bool AnnouncePayload::verify( const QByteArray& signing_public_key ) const
{
  if( m_signedBytes.isEmpty() )
    return false;
  return SigningIdentity::verify( signing_public_key, SigningLabels::c_announce, m_signedBytes, m_signature );
}

bool AnnouncePayload::isWellFormed() const noexcept
{
  return !m_uuid.isNull() && m_listenPort != 0 && m_e2ePublicKey.size() == c_keySize
         && m_signingPublicKey.size() == c_keySize && m_signature.size() == c_signatureSize;
}

QByteArray AnnouncePayload::fieldBytes() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  stream << m_uuid << m_listenPort;
  WireString::writeName( stream, m_displayName );
  stream << m_e2ePublicKey
         << m_signingPublicKey
         << static_cast<quint8>( m_nodeClass )
         << toWire( m_profileVersion )
         << toWire( m_avatarVersion )
         << m_validitySecs
         << m_flags
         << m_counter;
  m_circles.writeTo( stream );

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
  QString display_name;
  quint8 node_class = 0;
  qint64 profile_version_msecs = c_neverModifiedMarker;
  qint64 avatar_version_msecs = c_neverModifiedMarker;

  stream >> payload.m_uuid >> payload.m_listenPort;
  display_name = WireString::readName( stream ); // its own two-byte length: never past the bytes left
  if( !SignedPayloadLayout::nextLengthFits( stream ) )
    return AnnouncePayload();
  stream >> payload.m_e2ePublicKey;
  if( !SignedPayloadLayout::nextLengthFits( stream ) )
    return AnnouncePayload();
  stream >> payload.m_signingPublicKey
         >> node_class
         >> profile_version_msecs
         >> avatar_version_msecs
         >> payload.m_validitySecs
         >> payload.m_flags
         >> payload.m_counter;

  if( stream.status() != QDataStream::Ok )
    return AnnouncePayload();

  bool circles_ignored = false;
  payload.m_circles = CircleList::readFrom( stream, &circles_ignored );
  if( stream.status() != QDataStream::Ok )
    return AnnouncePayload();
  if( circles_ignored )
    qCDebug( lcNetwork ) << "AnnouncePayload ignores a circle list over" << CircleList::c_maxWireBytes << "bytes from" << qPrintable( payload.m_uuid.toString( QUuid::WithoutBraces ) );

  // Peer data: cleaned and cut, never refused -- TextRules. The signature
  // stays over the bytes as they arrived.
  payload.m_displayName = TextRules::cleanName( display_name );
  payload.m_nodeClass = node_class < static_cast<quint8>( NodeClass::NumNodeClasses ) ? static_cast<NodeClass>( node_class ) : NodeClass::Standard;
  payload.m_profileVersion = fromWire( profile_version_msecs );
  payload.m_avatarVersion = fromWire( avatar_version_msecs );
  payload.m_signature = signature;
  payload.m_signedBytes = SignedPayloadLayout::signedBytes( version, fields );

  if( ok != nullptr )
    *ok = true;
  return payload;
}
