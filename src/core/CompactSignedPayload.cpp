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


#include "CompactSignedPayload.h"
#include "CompactEnvelopeKind.h"
#include "SigningIdentity.h"
#include "SigningLabels.h"

#include <algorithm>

namespace
{

/** Format revision: fields grow inside the content, which runs to the end. */
constexpr quint8 c_formatVersion = 1;
constexpr quint8 c_oldestReadableVersion = 1;

constexpr qsizetype c_signatureSize = 64;
constexpr qsizetype c_signatureOffset = 2;
constexpr qsizetype c_fieldsOffset = c_signatureOffset + c_signatureSize;

[[nodiscard]] bool isCallsignCharacter( char c ) noexcept
{
  return ( c >= 'A' && c <= 'Z' ) || ( c >= '0' && c <= '9' ) || c == '/' || c == '-';
}

[[nodiscard]] QByteArray header( quint8 version )
{
  QByteArray bytes;
  bytes.append( static_cast<char>( version ) );
  bytes.append( static_cast<char>( CompactEnvelopeKind::Signed ) );
  return bytes;
}

} // anonymous namespace

static_assert( CompactSignedPayload::c_overhead == c_fieldsOffset + 2 * CompactShortId::c_size + 1 );

CompactSignedPayload::CompactSignedPayload( const CompactShortId& from, const CompactShortId& to, const QByteArray& callsign, quint8 content_kind, const QByteArray& content )
 : m_from( from ),
   m_to( to ),
   m_callsign( callsign ),
   m_contentKind( content_kind ),
   m_content( content )
{
}

bool CompactSignedPayload::sign( const SigningIdentity& signing_identity )
{
  if( !signing_identity.isValid() || !isWellFormed() )
    return false;

  const QByteArray signed_bytes = header( c_formatVersion ) + bytesAfterSignature();
  QByteArray signature;
  if( !signing_identity.sign( SigningLabels::c_compact, signed_bytes, signature ) )
    return false;

  m_signature = signature;
  m_signedBytes = signed_bytes;
  return true;
}

bool CompactSignedPayload::verify( const QByteArray& signing_public_key ) const
{
  if( m_signedBytes.isEmpty() )
    return false;
  return SigningIdentity::verify( signing_public_key, SigningLabels::c_compact, m_signedBytes, m_signature );
}

bool CompactSignedPayload::isWellFormed() const
{
  return m_contentKind != 0
         && m_callsign.size() <= c_maxCallsignSize
         && std::all_of( m_callsign.cbegin(), m_callsign.cend(), isCallsignCharacter );
}

QByteArray CompactSignedPayload::bytesAfterSignature() const
{
  QByteArray bytes;
  bytes.reserve( c_overhead - c_fieldsOffset + m_callsign.size() + 1 + m_content.size() );
  bytes.append( m_from.bytes() );
  bytes.append( m_to.bytes() );
  bytes.append( static_cast<char>( m_callsign.size() ) );
  bytes.append( m_callsign );
  bytes.append( static_cast<char>( m_contentKind ) );
  bytes.append( m_content );
  return bytes;
}

QByteArray CompactSignedPayload::toByteArray() const
{
  if( m_signedBytes.isEmpty() )
    return QByteArray();
  // The signed bytes begin with version and kind: the signature goes between them and the rest.
  return m_signedBytes.left( c_signatureOffset ) + m_signature + m_signedBytes.mid( c_signatureOffset );
}

CompactSignedPayload CompactSignedPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  if( bytes.size() < c_overhead + 1 )
    return CompactSignedPayload();
  const quint8 version = static_cast<quint8>( bytes.at( 0 ) );
  if( version < c_oldestReadableVersion || static_cast<quint8>( bytes.at( 1 ) ) != static_cast<quint8>( CompactEnvelopeKind::Signed ) )
    return CompactSignedPayload();

  qsizetype offset = c_fieldsOffset;
  CompactSignedPayload payload;
  payload.m_from = CompactShortId::fromBytes( bytes.mid( offset, CompactShortId::c_size ) );
  offset += CompactShortId::c_size;
  payload.m_to = CompactShortId::fromBytes( bytes.mid( offset, CompactShortId::c_size ) );
  offset += CompactShortId::c_size;
  const qsizetype callsign_size = static_cast<quint8>( bytes.at( offset ) );
  offset += 1;
  if( bytes.size() < offset + callsign_size + 1 )
    return CompactSignedPayload();
  payload.m_callsign = bytes.mid( offset, callsign_size );
  offset += callsign_size;
  payload.m_contentKind = static_cast<quint8>( bytes.at( offset ) );
  offset += 1;
  if( payload.m_contentKind == 0 )
    return CompactSignedPayload();
  payload.m_content = bytes.mid( offset );

  payload.m_signature = bytes.mid( c_signatureOffset, c_signatureSize );
  payload.m_signedBytes = bytes.left( c_signatureOffset ) + bytes.mid( c_fieldsOffset );

  if( ok != nullptr )
    *ok = true;
  return payload;
}
