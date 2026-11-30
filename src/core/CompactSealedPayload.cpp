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


#include "CompactSealedPayload.h"
#include "AesGcm.h"
#include "CompactEnvelopeKind.h"
#include "CompactPairKeys.h"

#include <QRandomGenerator>

#include <openssl/crypto.h>

#include <array>

namespace
{

/** Format revision: nothing grows outside the ciphertext (see the class). */
constexpr quint8 c_formatVersion = 1;
constexpr quint8 c_oldestReadableVersion = 1;

constexpr qsizetype c_tagSize = 4;
constexpr qsizetype c_headerSize = 2 + c_tagSize + AesGcm::c_nonceSize; // version, kind, tag, nonce: the AAD

[[nodiscard]] const quint8* bytesOf( const QByteArray& bytes ) noexcept
{
  return reinterpret_cast<const quint8*>( bytes.constData() );
}

[[nodiscard]] QByteArray randomNonce()
{
  std::array<quint32, 3> words{};
  QRandomGenerator::system()->fillRange( words.data(), static_cast<qsizetype>( words.size() ) );
  return QByteArray( reinterpret_cast<const char*>( words.data() ), AesGcm::c_nonceSize );
}

} // anonymous namespace

static_assert( CompactSealedPayload::c_overhead == c_headerSize + AesGcm::c_tagSize );

CompactSealedPayload CompactSealedPayload::seal( const CompactPairKeys& keys, quint8 content_kind, const QByteArray& content, bool* ok )
{
  return sealWithNonce( keys, content_kind, content, randomNonce(), ok );
}

CompactSealedPayload CompactSealedPayload::sealWithNonce( const CompactPairKeys& keys, quint8 content_kind, const QByteArray& content, const QByteArray& nonce, bool* ok )
{
  if( ok != nullptr )
    *ok = false;
  if( !keys.isValid() || content_kind == 0 || nonce.size() != AesGcm::c_nonceSize )
    return CompactSealedPayload();

  CompactSealedPayload payload;
  payload.m_version = c_formatVersion;
  payload.m_nonce = nonce;
  payload.m_tag = keys.macFromLocal( nonce ).left( c_tagSize );

  QByteArray plaintext;
  plaintext.reserve( 1 + content.size() );
  plaintext.append( static_cast<char>( content_kind ) );
  plaintext.append( content );

  const QByteArray aad = payload.associatedData();
  payload.m_ciphertext.resize( plaintext.size() );
  payload.m_gcmTag.resize( AesGcm::c_tagSize );
  const bool sealed = AesGcm::encrypt( bytesOf( keys.sealKey() ), bytesOf( nonce ),
                                       bytesOf( aad ), static_cast<int>( aad.size() ),
                                       bytesOf( plaintext ), plaintext.size(),
                                       reinterpret_cast<quint8*>( payload.m_ciphertext.data() ),
                                       reinterpret_cast<quint8*>( payload.m_gcmTag.data() ) );
  OPENSSL_cleanse( plaintext.data(), static_cast<std::size_t>( plaintext.size() ) );
  if( !sealed )
    return CompactSealedPayload();

  if( ok != nullptr )
    *ok = true;
  return payload;
}

bool CompactSealedPayload::isFromPeer( const CompactPairKeys& keys ) const
{
  if( !keys.isValid() || m_tag.size() != c_tagSize )
    return false;
  const QByteArray expected = keys.macFromPeer( m_nonce ).left( c_tagSize );
  return CRYPTO_memcmp( expected.constData(), m_tag.constData(), static_cast<std::size_t>( c_tagSize ) ) == 0;
}

bool CompactSealedPayload::open( const CompactPairKeys& keys, quint8& content_kind, QByteArray& content ) const
{
  if( !keys.isValid() || m_ciphertext.isEmpty() || m_gcmTag.size() != AesGcm::c_tagSize )
    return false;

  const QByteArray aad = associatedData();
  QByteArray plaintext( m_ciphertext.size(), Qt::Uninitialized );
  if( !AesGcm::decrypt( bytesOf( keys.sealKey() ), bytesOf( m_nonce ),
                        bytesOf( aad ), static_cast<int>( aad.size() ),
                        bytesOf( m_ciphertext ), m_ciphertext.size(),
                        bytesOf( m_gcmTag ), reinterpret_cast<quint8*>( plaintext.data() ) ) )
    return false;

  const quint8 kind = static_cast<quint8>( plaintext.at( 0 ) );
  if( kind == 0 )
    return false;

  content_kind = kind;
  content = plaintext.mid( 1 );
  return true;
}

QByteArray CompactSealedPayload::associatedData() const
{
  QByteArray aad;
  aad.reserve( c_headerSize );
  aad.append( static_cast<char>( m_version ) );
  aad.append( static_cast<char>( CompactEnvelopeKind::Sealed ) );
  aad.append( m_tag );
  aad.append( m_nonce );
  return aad;
}

QByteArray CompactSealedPayload::toByteArray() const
{
  if( m_version == 0 )
    return QByteArray();
  return associatedData() + m_ciphertext + m_gcmTag;
}

CompactSealedPayload CompactSealedPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  // At least one byte of ciphertext: the content kind is always sealed.
  if( bytes.size() < c_overhead + 1 )
    return CompactSealedPayload();
  const quint8 version = static_cast<quint8>( bytes.at( 0 ) );
  if( version < c_oldestReadableVersion || static_cast<quint8>( bytes.at( 1 ) ) != static_cast<quint8>( CompactEnvelopeKind::Sealed ) )
    return CompactSealedPayload();

  CompactSealedPayload payload;
  payload.m_version = version;
  payload.m_tag = bytes.mid( 2, c_tagSize );
  payload.m_nonce = bytes.mid( 2 + c_tagSize, AesGcm::c_nonceSize );
  payload.m_ciphertext = bytes.mid( c_headerSize, bytes.size() - c_overhead );
  payload.m_gcmTag = bytes.right( AesGcm::c_tagSize );

  if( ok != nullptr )
    *ok = true;
  return payload;
}
