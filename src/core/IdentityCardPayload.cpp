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


#include "IdentityCardPayload.h"
#include "WireString.h"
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

void IdentityCardPayload::invalidateSignature() noexcept
{
  m_signature.clear();
  m_signedBytes.clear();
}

bool IdentityCardPayload::sign( const SigningIdentity& signing_identity )
{
  if( !signing_identity.isValid() )
    return false;

  invalidateSignature();
  m_signingPublicKey = signing_identity.publicKey();
  const QByteArray signed_bytes = SignedPayloadLayout::signedBytes( c_formatVersion, fieldBytes() );
  QByteArray signature;
  if( !signing_identity.sign( SigningLabels::c_identityCard, signed_bytes, signature ) )
    return false;

  m_signature = signature;
  m_signedBytes = signed_bytes;
  return true;
}

bool IdentityCardPayload::verify( const QByteArray& signing_public_key ) const
{
  if( m_signedBytes.isEmpty() )
    return false;
  return SigningIdentity::verify( signing_public_key, SigningLabels::c_identityCard, m_signedBytes, m_signature );
}

bool IdentityCardPayload::isWellFormed() const noexcept
{
  return !m_uuid.isNull() && m_e2ePublicKey.size() == c_keySize && m_signingPublicKey.size() == c_keySize && m_signature.size() == c_signatureSize;
}

QByteArray IdentityCardPayload::fieldBytes() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  stream << m_uuid;
  WireString::writeName( stream, m_displayName );
  stream << m_e2ePublicKey << m_signingPublicKey;
  WireString::writeId( stream, m_colorHex );
  stream << toWire( m_profileVersion );

  return bytes;
}

QByteArray IdentityCardPayload::toByteArray() const
{
  return SignedPayloadLayout::assemble( c_formatVersion, m_signature, fieldBytes() );
}

IdentityCardPayload IdentityCardPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  quint8 version = 0;
  QByteArray signature;
  QByteArray fields;
  if( !SignedPayloadLayout::split( bytes, version, signature, fields ) || version < c_oldestReadableVersion )
    return IdentityCardPayload();

  QDataStream stream( fields );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  IdentityCardPayload card;
  QString display_name;
  qint64 profile_version_msecs = c_neverModifiedMarker;

  // Every variable-length field is checked before it is read: a card
  // travels through relays and other members, so its length prefixes are
  // anyone's (SignedPayloadLayout::nextLengthFits()).
  stream >> card.m_uuid;
  display_name = WireString::readName( stream ); // its own two-byte length: never past the bytes left
  if( !SignedPayloadLayout::nextLengthFits( stream ) )
    return IdentityCardPayload();
  stream >> card.m_e2ePublicKey;
  if( !SignedPayloadLayout::nextLengthFits( stream ) )
    return IdentityCardPayload();
  stream >> card.m_signingPublicKey;
  card.m_colorHex = WireString::readId( stream );
  stream >> profile_version_msecs;

  if( stream.status() != QDataStream::Ok )
    return IdentityCardPayload();

  // Peer data: cleaned and cut, never refused -- TextRules. The signature
  // stays over the bytes as they arrived.
  card.m_displayName = TextRules::cleanName( display_name );
  card.m_profileVersion = fromWire( profile_version_msecs );
  card.m_signature = signature;
  card.m_signedBytes = SignedPayloadLayout::signedBytes( version, fields );

  if( ok != nullptr )
    *ok = true;
  return card;
}
