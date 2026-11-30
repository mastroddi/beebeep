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



#include "CompactPublicPayload.h"
#include "SigningIdentity.h"
#include "SigningLabels.h"

#include <QtEndian>

namespace
{

/** Format revision: fields grow inside the content, which runs to the end. */
constexpr quint8 c_formatVersion = 1;
constexpr quint8 c_oldestReadableVersion = 1;

constexpr qsizetype c_keyOffset = 2;
constexpr qsizetype c_signatureSize = 64;
constexpr qsizetype c_signatureOffset = c_keyOffset + CompactPublicPayload::c_publicKeySize;
constexpr qsizetype c_fieldsOffset = c_signatureOffset + c_signatureSize;

[[nodiscard]] constexpr bool isPublicKind( quint8 value ) noexcept
{
  return value == static_cast<quint8>( CompactEnvelopeKind::Public ) || value == static_cast<quint8>( CompactEnvelopeKind::PublicUrgent );
}

} // anonymous namespace

static_assert( c_fieldsOffset == CompactPublicPayload::c_sentOffset );
static_assert( CompactPublicPayload::c_overhead == c_fieldsOffset + 4 + 1 );

CompactPublicPayload::CompactPublicPayload( CompactEnvelopeKind kind, quint32 sent_at_secs, quint8 content_kind, const QByteArray& content )
  : m_kind( kind )
  , m_sentAtSecs( sent_at_secs )
  , m_contentKind( content_kind )
  , m_content( content )
{
}

bool CompactPublicPayload::isWellFormed() const noexcept
{
  return isPublicKind( static_cast<quint8>( m_kind ) ) && m_contentKind != 0;
}

bool CompactPublicPayload::sign( const SigningIdentity& signing_identity )
{
  if( !signing_identity.isValid() || !isWellFormed() || signing_identity.publicKey().size() != c_publicKeySize )
    return false;

  const QByteArray public_key = signing_identity.publicKey();
  QByteArray signed_bytes;
  signed_bytes.append( static_cast<char>( c_formatVersion ) );
  signed_bytes.append( static_cast<char>( m_kind ) );
  signed_bytes.append( public_key );
  signed_bytes.append( bytesAfterSignature() );
  QByteArray signature;
  if( !signing_identity.sign( SigningLabels::c_compactPublic, signed_bytes, signature ) )
    return false;

  m_publicKey = public_key;
  m_signature = signature;
  m_signedBytes = signed_bytes;
  return true;
}

bool CompactPublicPayload::verify() const
{
  if( m_signedBytes.isEmpty() )
    return false;
  return SigningIdentity::verify( m_publicKey, SigningLabels::c_compactPublic, m_signedBytes, m_signature );
}

QByteArray CompactPublicPayload::bytesAfterSignature() const
{
  QByteArray bytes( 4, '\0' );
  qToBigEndian( m_sentAtSecs, bytes.data() );
  bytes.append( static_cast<char>( m_contentKind ) );
  bytes.append( m_content );
  return bytes;
}

QByteArray CompactPublicPayload::toByteArray() const
{
  if( m_signedBytes.isEmpty() )
    return QByteArray();
  // The signed bytes run version, kind, key, then the rest: the signature goes between the key and the rest.
  return m_signedBytes.left( c_signatureOffset ) + m_signature + m_signedBytes.mid( c_signatureOffset );
}

CompactPublicPayload CompactPublicPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  if( bytes.size() < c_overhead )
    return CompactPublicPayload();
  const quint8 version = static_cast<quint8>( bytes.at( 0 ) );
  const quint8 kind = static_cast<quint8>( bytes.at( 1 ) );
  const quint8 content_kind = static_cast<quint8>( bytes.at( c_overhead - 1 ) );
  if( version < c_oldestReadableVersion || !isPublicKind( kind ) || content_kind == 0 )
    return CompactPublicPayload();

  CompactPublicPayload payload;
  payload.m_kind = static_cast<CompactEnvelopeKind>( kind );
  payload.m_publicKey = bytes.mid( c_keyOffset, c_publicKeySize );
  payload.m_signature = bytes.mid( c_signatureOffset, c_signatureSize );
  payload.m_sentAtSecs = qFromBigEndian<quint32>( bytes.constData() + c_sentOffset );
  payload.m_contentKind = content_kind;
  payload.m_content = bytes.mid( c_overhead );
  payload.m_signedBytes = bytes.left( c_signatureOffset ) + bytes.mid( c_fieldsOffset );

  if( ok != nullptr )
    *ok = true;
  return payload;
}
