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


#include "HelloSeal.h"
#include "Message.h"
#include "HkdfSha256.h"
#include "NetworkPasswordKeys.h"
#include "SecretBytes.h"

#include <QList>
#include <QRandomGenerator>


#include <algorithm>
#include <cstring>

namespace
{

/** Wire constant: the per-frame derivation's label, bound with its terminating NUL (passed with sizeof). */
constexpr char c_frameLabel[] = "beebeep-hello-v1";

/** Key and nonce, drawn together from one HKDF. */
constexpr int c_frameKeyMaterialSize = AesGcm::c_keySize + AesGcm::c_nonceSize;

static_assert( HelloSeal::c_saltSize % static_cast<int>( sizeof( quint32 ) ) == 0 );

/** The frame's key || nonce, or false; the caller wipes key_material whatever the result. */
bool deriveFrameKey( const QByteArray& hello_key, HelloSeal::Role sender, const char* salt, QByteArray& key_material )
{
  QByteArray info( c_frameLabel, sizeof( c_frameLabel ) );
  info.append( static_cast<char>( sender ) );
  info.append( salt, HelloSeal::c_saltSize );
  return HkdfSha256::derive( hello_key, info, c_frameKeyMaterialSize, key_material );
}

} // anonymous namespace

HelloSeal::HelloSeal( const NetworkPasswordKeys& keys )
 : m_key( keys.helloKey() )
{
}

HelloSeal::~HelloSeal()
{
  wipe();
}

HelloSeal& HelloSeal::operator=( const HelloSeal& other )
{
  if( this != &other )
  {
    wipe();
    m_key = other.m_key;
  }
  return *this;
}

void HelloSeal::wipe() noexcept
{
  if( m_key.isDetached() )
    SecretBytes::wipe( m_key );
}

QByteArray HelloSeal::seal( Role sender, const QByteArray& plaintext ) const
{
  if( !isValid() )
    return {};

  QByteArray sealed( c_overhead + plaintext.size(), Qt::Uninitialized );
  quint8* const header = reinterpret_cast<quint8*>( sealed.data() );
  header[ 0 ] = c_formatVersion;
  {
    // Words filled apart and copied in: the salt starts one byte into the
    // buffer, where a quint32 write would be misaligned. Public, nothing to wipe.
    quint32 salt_words[ c_saltSize / static_cast<int>( sizeof( quint32 ) ) ];
    QRandomGenerator::system()->fillRange( salt_words );
    std::memcpy( header + 1, salt_words, c_saltSize );
  }

  QByteArray key_material;
  if( !deriveFrameKey( m_key, sender, sealed.constData() + 1, key_material ) )
  {
    SecretBytes::wipe( key_material );
    return {};
  }

  quint8* const ciphertext = header + c_headerSize;
  quint8* const tag = ciphertext + plaintext.size();
  const quint8* const key = reinterpret_cast<const quint8*>( key_material.constData() );
  const bool ok = AesGcm::encrypt( key, key + AesGcm::c_keySize, header, c_headerSize,
                                   reinterpret_cast<const quint8*>( plaintext.constData() ), plaintext.size(),
                                   ciphertext, tag );
  SecretBytes::wipe( key_material );
  if( !ok )
  {
    SecretBytes::wipe( sealed );
    return {};
  }
  return sealed;
}

HelloSeal::OpenResult HelloSeal::open( Role sender, const QByteArray& sealed, QByteArray& out_plaintext ) const
{
  if( !isValid() )
    return OpenResult::NoKey;

  if( sealed.size() < c_overhead )
    return OpenResult::TooShort;

  const quint8* const header = reinterpret_cast<const quint8*>( sealed.constData() );
  if( header[ 0 ] >= Message::oldestReadableVersion() ) // a frame version only grows: a later BeeBEEP's Hello in clear too
    return OpenResult::NotSealed;
  if( header[ 0 ] > c_formatVersion )
    return OpenResult::NewerVersion;
  if( header[ 0 ] != c_formatVersion )
    return OpenResult::UnknownVersion;

  QByteArray key_material;
  if( !deriveFrameKey( m_key, sender, sealed.constData() + 1, key_material ) )
  {
    SecretBytes::wipe( key_material );
    return OpenResult::NotAuthentic;
  }

  const quint8* const ciphertext = header + c_headerSize;
  const qsizetype ciphertext_size = sealed.size() - c_overhead;
  const quint8* const tag = ciphertext + ciphertext_size;
  const quint8* const key = reinterpret_cast<const quint8*>( key_material.constData() );
  QByteArray plaintext( ciphertext_size, Qt::Uninitialized );
  const bool ok = AesGcm::decrypt( key, key + AesGcm::c_keySize, header, c_headerSize,
                                   ciphertext, ciphertext_size, tag,
                                   reinterpret_cast<quint8*>( plaintext.data() ) );
  SecretBytes::wipe( key_material );
  if( !ok )
  {
    SecretBytes::wipe( plaintext );
    return OpenResult::NotAuthentic;
  }

  out_plaintext = plaintext;
  return OpenResult::Opened;
}

QByteArray HelloSeal::decoy( qsizetype plaintext_size )
{
  // The same source as seal()'s salt: no byte of it may be told apart.
  const qsizetype size = c_overhead + std::max<qsizetype>( plaintext_size, 0 );
  QList<quint32> words( ( size + static_cast<qsizetype>( sizeof( quint32 ) ) - 1 ) / static_cast<qsizetype>( sizeof( quint32 ) ) );
  QRandomGenerator::system()->fillRange( words.data(), words.size() );
  QByteArray frame( reinterpret_cast<const char*>( words.constData() ), size );
  frame[ 0 ] = static_cast<char>( c_formatVersion );
  return frame;
}

QByteArray HelloSeal::versionNotice()
{
  return QByteArray( 1, static_cast<char>( c_formatVersion ) );
}

std::optional<quint8> HelloSeal::noticedVersion( const QByteArray& frame ) noexcept
{
  if( frame.size() != c_versionNoticeSize )
    return std::nullopt;
  return static_cast<quint8>( frame.at( 0 ) );
}

const char* HelloSeal::describe( OpenResult result ) noexcept
{
  switch( result )
  {
  case OpenResult::Opened:
    return "opened";
  case OpenResult::NoKey:
    return "no network password key to open it with";
  case OpenResult::TooShort:
    return "too short to be sealed";
  case OpenResult::UnknownVersion:
    return "sealed in a format this build never wrote";
  case OpenResult::NewerVersion:
    return "sealed in a format newer than this build's -- a newer BeeBEEP? (unauthenticated, not trusted)";
  case OpenResult::NotAuthentic:
    return "failed authentication -- another network password, or modified on the way";
  case OpenResult::NotSealed:
    return "not sealed -- the peer has no network password";
  }
  return "unknown result";
}
