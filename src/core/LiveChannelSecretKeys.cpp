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

#include "LiveChannelSecretKeys.h"
#include "HkdfSha256.h"

#include <QtEndian>

#include <openssl/crypto.h>
#include <openssl/evp.h>

#include <algorithm>
#include <cstring>

namespace
{

/** Wire-adjacent labels: both sides derive the same keys and ids from the same secret. */
constexpr char c_sealKeyLabel[] = "beebeep-live-key-v3";
constexpr char c_maskKeyLabel[] = "beebeep-live-hp-v3";
constexpr char c_receiverIdLabel[] = "beebeep-live-id-v3";

[[nodiscard]] QByteArray labelOf( const char* label )
{
  return QByteArray( label, static_cast<qsizetype>( std::strlen( label ) ) );
}

/** @brief HKDF into out, the intermediate copy wiped. */
[[nodiscard]] bool deriveInto( const QByteArray& secret, const QByteArray& info, quint8* out, int size )
{
  QByteArray derived;
  if( !HkdfSha256::derive( secret, info, size, derived ) || derived.size() != size )
    return false;
  std::memcpy( out, derived.constData(), static_cast<std::size_t>( size ) );
  OPENSSL_cleanse( derived.data(), static_cast<std::size_t>( derived.size() ) );
  return true;
}

} // anonymous namespace

void LiveChannelSecretKeys::CipherContextDeleter::operator()( evp_cipher_ctx_st* context ) const noexcept
{
  EVP_CIPHER_CTX_free( context ); // it cleanses the key schedule
}

LiveChannelSecretKeys::LiveChannelSecretKeys() = default;

LiveChannelSecretKeys::~LiveChannelSecretKeys()
{
  OPENSSL_cleanse( m_sealKey.data(), m_sealKey.size() );
}

std::unique_ptr<LiveChannelSecretKeys> LiveChannelSecretKeys::derive( const quint8* secret )
{
  std::unique_ptr<LiveChannelSecretKeys> keys( new LiveChannelSecretKeys() );
  QByteArray ikm( reinterpret_cast<const char*>( secret ), c_secretSize );
  std::array<quint8, AesGcm::c_keySize> mask_key{};
  bool ok = deriveInto( ikm, labelOf( c_sealKeyLabel ), keys->m_sealKey.data(), AesGcm::c_keySize )
            && deriveInto( ikm, labelOf( c_maskKeyLabel ), mask_key.data(), AesGcm::c_keySize );
  for( int index = 0; ok && index < c_receiverIdCount; ++index )
  {
    std::array<quint8, 4> id{};
    ok = deriveInto( ikm, labelOf( c_receiverIdLabel ) + char( index ), id.data(), static_cast<int>( id.size() ) );
    keys->m_receiverIds[ static_cast<std::size_t>( index ) ] = qFromBigEndian<quint32>( id.data() );
  }
  OPENSSL_cleanse( ikm.data(), static_cast<std::size_t>( ikm.size() ) );

  if( ok )
  {
    keys->mp_maskContext.reset( EVP_CIPHER_CTX_new() );
    ok = keys->mp_maskContext && EVP_EncryptInit_ex( keys->mp_maskContext.get(), EVP_aes_256_ecb(), nullptr, mask_key.data(), nullptr ) == 1
         && EVP_CIPHER_CTX_set_padding( keys->mp_maskContext.get(), 0 ) == 1;
  }
  OPENSSL_cleanse( mask_key.data(), mask_key.size() );
  if( !ok )
    return nullptr;
  return keys;
}

quint32 LiveChannelSecretKeys::receiverId( int index ) const noexcept
{
  if( index < 0 || index >= c_receiverIdCount )
    return 0;
  return m_receiverIds[ static_cast<std::size_t>( index ) ];
}

bool LiveChannelSecretKeys::idsAreUsable() const noexcept
{
  std::array<quint32, c_receiverIdCount> sorted = m_receiverIds;
  std::ranges::sort( sorted );
  return sorted.front() != 0 && std::ranges::adjacent_find( sorted ) == sorted.end();
}

bool LiveChannelSecretKeys::headerMask( const quint8* sample, std::array<quint8, c_maskSize>& mask ) const
{
  std::array<quint8, c_sampleSize> block{};
  int written = 0;
  // ECB with no padding keeps no state between blocks: the one context serves every frame.
  const bool ok = EVP_EncryptUpdate( mp_maskContext.get(), block.data(), &written, sample, c_sampleSize ) == 1 && written == c_sampleSize;
  if( ok )
    std::copy_n( block.begin(), c_maskSize, mask.begin() );
  OPENSSL_cleanse( block.data(), block.size() );
  return ok;
}
