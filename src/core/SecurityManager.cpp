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

#include "SecurityManager.h"
#include "AesGcm.h"
#include "Log.h"
#include "Argon2id.h"
#include "Pbkdf2Sha256.h"

#include <QtCore/QCryptographicHash>
#include <QtCore/QMutexLocker>
#include <QtCore/QRandomGenerator>

#include <openssl/evp.h>
#include <openssl/crypto.h>

#include <algorithm>
#include <atomic>
#include <cstring>

namespace
{

// Password based blob: magic + version + kdf id + cipher id + cost byte +
// cost word(BE) + salt + nonce, all authenticated as AAD, followed by
// ciphertext (same length as plaintext, GCM has no padding) and the tag.
// The cost is the KDF's: PBKDF2's byte is 0 (written "reserved" before
// Argon2id came) and its word the iterations; Argon2id's byte is the
// passes << 4 | the lanes, its word the memory in KiB.
constexpr char c_magic[ 4 ] = { 'B', 'B', 'S', '2' };
constexpr quint8 c_formatVersion = 2;
/** A database value: the same header, then the context-format byte (encryptForDatabase()). */
constexpr quint8 c_databaseFormatVersion = 3;
constexpr int c_offsetContextFormat = 40;
constexpr quint8 c_kdfPbkdf2HmacSha256 = 1;
constexpr quint8 c_kdfArgon2id = 2;
constexpr quint8 c_cipherAes256Gcm = 2;

constexpr int c_offsetVersion    = 4;
constexpr int c_offsetKdf        = 5;
constexpr int c_offsetCipher     = 6;
constexpr int c_offsetCostByte   = 7;
constexpr int c_offsetCostWord   = 8;
constexpr int c_offsetSalt       = 12;
constexpr int c_offsetNonce      = 28;

static_assert( c_offsetNonce + SecurityManager::c_nonceSize == SecurityManager::c_headerSize );

// Key based blob: version + nonce, authenticated as AAD, followed by
// ciphertext and the tag. No KDF fields: the caller supplies an
// already-established key directly. **Deliberately no magic**: it travels
// only inside a link's frame or a relay envelope that already say what it
// is, so the one byte left is the version (2; 1 was "BBK1", version and
// three zero bytes -- 7 more per frame, no reader kept: no 6.x had been
// released).
constexpr quint8 c_keyFormatVersion = 2;
/** The same blob sealed with associated data of its own beside the header (a relay envelope's): never read as a 2, nor the reverse. */
constexpr quint8 c_keyFormatVersionWithAad = 3;

constexpr int c_keyOffsetVersion = 0;
constexpr int c_keyOffsetNonce   = 1;

static_assert( c_keyOffsetNonce + SecurityManager::c_nonceSize == SecurityManager::c_keyHeaderSize );

inline void store32be( quint8* p, quint32 v ) noexcept
{
  p[ 0 ] = static_cast<quint8>( v >> 24 );
  p[ 1 ] = static_cast<quint8>( v >> 16 );
  p[ 2 ] = static_cast<quint8>( v >>  8 );
  p[ 3 ] = static_cast<quint8>( v );
}

[[nodiscard]] inline quint32 load32be( const quint8* p ) noexcept
{
  return ( static_cast<quint32>( p[ 0 ] ) << 24 ) |
         ( static_cast<quint32>( p[ 1 ] ) << 16 ) |
         ( static_cast<quint32>( p[ 2 ] ) <<  8 ) |
           static_cast<quint32>( p[ 3 ] );
}

void secureZero( void* data, std::size_t size ) noexcept
{
  if( data == nullptr || size == 0 )
  {
    return;
  }

  OPENSSL_cleanse( data, size );
}

void secureZero( QByteArray& bytes ) noexcept
{
  if( bytes.isEmpty() )
  {
    return;
  }

  secureZero( bytes.data(), static_cast<std::size_t>( bytes.size() ) );
}

} // anonymous namespace

//////////////////////////////////////////////////////////////////////
// construction
//////////////////////////////////////////////////////////////////////

SecurityManager::DerivedKey::DerivedKey()
{
  std::memset( cipherKey, 0, sizeof( cipherKey ) );
}

SecurityManager::DerivedKey::~DerivedKey()
{
  secureZero( cipherKey, sizeof( cipherKey ) );
}

SecurityManager::SecurityManager( quint32 kdf_iterations, quint32 argon2_memory_kib )
 : m_kdfIterations( kdf_iterations == 0 ? c_defaultKdfIterations : std::min( kdf_iterations, c_maxKdfIterations ) ),
   m_argon2MemoryKib( argon2_memory_kib == 0 ? c_defaultArgon2MemoryKib
                                             : std::clamp( argon2_memory_kib, 8 * c_defaultArgon2Lanes, Argon2id::c_maxMemoryKib ) ),
   m_keyCacheEnabled( true ),
   m_keyCache( c_keyCacheCapacity )
{
}

SecurityManager::~SecurityManager()
{
  clearKeyCache();
}

//////////////////////////////////////////////////////////////////////
// key derivation and its cache
//////////////////////////////////////////////////////////////////////

QByteArray SecurityManager::cacheKeyFor( const QByteArray& password_utf8,
                                         const quint8* salt,
                                         quint8 kdf,
                                         quint8 cost_byte,
                                         quint32 cost_word ) const
{
  quint8 length_prefix[ 4 ];
  quint8 cost_bytes[ 6 ] = { kdf, cost_byte };
  store32be( length_prefix, static_cast<quint32>( password_utf8.size() ) );
  store32be( cost_bytes + 2, cost_word );

  QCryptographicHash hash( QCryptographicHash::Sha256 );
  hash.addData( QByteArrayView( length_prefix, 4 ) );
  hash.addData( password_utf8 );
  hash.addData( QByteArrayView( salt, c_saltSize ) );
  hash.addData( QByteArrayView( cost_bytes, sizeof( cost_bytes ) ) );
  return hash.result();
}

bool SecurityManager::deriveKey( const QByteArray& password_utf8,
                                 const quint8* salt,
                                 quint8 kdf,
                                 quint8 cost_byte,
                                 quint32 cost_word,
                                 DerivedKey& key ) const
{
  const bool use_cache = m_keyCacheEnabled.load( std::memory_order_relaxed );
  QByteArray cache_key;

  if( use_cache )
  {
    cache_key = cacheKeyFor( password_utf8, salt, kdf, cost_byte, cost_word );

    QMutexLocker locker( &m_cacheMutex );
    if( const DerivedKey* cached = m_keyCache.object( cache_key ) )
    {
      std::memcpy( key.cipherKey, cached->cipherKey, c_keySize );
      return true;
    }
  }

  // Straight into the key, no intermediate copy to wipe. Every count that
  // reaches here is bounded (the constructor and the reader): PBKDF2's at
  // most c_maxKdfIterations, well inside an int; Argon2id's within what
  // Argon2id::derive() accepts, which checks again.
  const bool derived = kdf == c_kdfArgon2id
    ? Argon2id::derive( password_utf8, QByteArrayView( salt, c_saltSize ), cost_byte >> 4, cost_word, cost_byte & 0x0f,
                        key.cipherKey, c_keySize )
    : Pbkdf2Sha256::derive( password_utf8, QByteArrayView( salt, c_saltSize ), static_cast<int>( cost_word ),
                            key.cipherKey, c_keySize );
  if( !derived )
  {
    return false;
  }

  if( !use_cache )
  {
    return true;
  }

  QMutexLocker locker( &m_cacheMutex );

  if( !m_keyCacheEnabled.load( std::memory_order_relaxed ) )
  {
    return true;
  }

  if( m_keyCache.contains( cache_key ) )
  {
    return true;
  }

  auto* entry = new DerivedKey();
  std::memcpy( entry->cipherKey, key.cipherKey, c_keySize );

  m_keyCache.insert( cache_key, entry );
  return true;
}

void SecurityManager::setKeyCacheEnabled( bool enabled )
{
  m_keyCacheEnabled.store( enabled, std::memory_order_relaxed );
  if( !enabled )
  {
    clearKeyCache();
  }
}

bool SecurityManager::isKeyCacheEnabled() const noexcept
{
  return m_keyCacheEnabled.load( std::memory_order_relaxed );
}

void SecurityManager::clearKeyCache()
{
  QMutexLocker locker( &m_cacheMutex );
  m_keyCache.clear();
}

int SecurityManager::keyCacheSize() const
{
  QMutexLocker locker( &m_cacheMutex );
  return static_cast<int>( m_keyCache.size() );
}

//////////////////////////////////////////////////////////////////////
// password based encryption and decryption
//////////////////////////////////////////////////////////////////////

QByteArray SecurityManager::encryptText( const QString& text,
                                        const QByteArray& password ) const
{
  return encryptBuffer( text.toUtf8(), password );
}

QString SecurityManager::decryptText( const QByteArray& encrypted_array,
                                      const QByteArray& password ) const
{
  const QByteArray plaintext = decryptBuffer( encrypted_array, password );
  if( plaintext.isNull() )
  {
    return QString();
  }

  return plaintext.isEmpty() ? QStringLiteral( "" )
                             : QString::fromUtf8( plaintext );
}

QByteArray SecurityManager::encryptBuffer( const QByteArray& buffer,
                                          const QByteArray& password ) const
{
  if( password.isEmpty() )
  {
    qCWarning( lcNetwork ) << "SecurityManager: password cannot be empty";
    return {};
  }

  QByteArray blob( c_overhead + buffer.size(), Qt::Uninitialized );
  quint8* const data = reinterpret_cast<quint8*>( blob.data() );

  std::memcpy( data, c_magic, sizeof( c_magic ) );
  data[ c_offsetVersion ]  = c_formatVersion;
  data[ c_offsetKdf ]      = c_kdfPbkdf2HmacSha256;
  data[ c_offsetCipher ]   = c_cipherAes256Gcm;
  data[ c_offsetCostByte ] = 0;
  store32be( data + c_offsetCostWord, m_kdfIterations );

  {
    constexpr int c_random_words = ( c_saltSize + c_nonceSize ) / static_cast<int>( sizeof( quint32 ) );
    quint32 random_words[ c_random_words ];
    QRandomGenerator::system()->fillRange( random_words, c_random_words );
    std::memcpy( data + c_offsetSalt, random_words, c_saltSize + c_nonceSize );
    secureZero( random_words, sizeof( random_words ) );
  }

  DerivedKey key;
  if( !deriveKey( password, data + c_offsetSalt, c_kdfPbkdf2HmacSha256, 0, m_kdfIterations, key ) )
  {
    secureZero( blob );
    qCWarning( lcNetwork ) << "SecurityManager: key derivation failed";
    return {};
  }

  quint8* const ciphertext = data + c_headerSize;
  quint8* const tag = ciphertext + buffer.size();

  const bool ok = AesGcm::encrypt( key.cipherKey, data + c_offsetNonce,
                                  data, c_headerSize,
                                  reinterpret_cast<const quint8*>( buffer.constData() ), buffer.size(),
                                  ciphertext, tag );

  if( !ok )
  {
    secureZero( blob );
    qCWarning( lcNetwork ) << "SecurityManager: encryption failed";
    return {};
  }

  return blob;
}

QByteArray SecurityManager::encryptBufferArgon2id( const QByteArray& buffer,
                                                  const QByteArray& password ) const
{
  if( password.isEmpty() )
  {
    qCWarning( lcCore ) << "SecurityManager: password cannot be empty";
    return {};
  }

  QByteArray blob( c_overhead + buffer.size(), Qt::Uninitialized );
  quint8* const data = reinterpret_cast<quint8*>( blob.data() );

  const quint8 cost_byte = static_cast<quint8>( ( c_defaultArgon2TimeCost << 4 ) | c_defaultArgon2Lanes );
  std::memcpy( data, c_magic, sizeof( c_magic ) );
  data[ c_offsetVersion ]  = c_formatVersion;
  data[ c_offsetKdf ]      = c_kdfArgon2id;
  data[ c_offsetCipher ]   = c_cipherAes256Gcm;
  data[ c_offsetCostByte ] = cost_byte;
  store32be( data + c_offsetCostWord, m_argon2MemoryKib );

  {
    constexpr int c_random_words = ( c_saltSize + c_nonceSize ) / static_cast<int>( sizeof( quint32 ) );
    quint32 random_words[ c_random_words ];
    QRandomGenerator::system()->fillRange( random_words, c_random_words );
    std::memcpy( data + c_offsetSalt, random_words, c_saltSize + c_nonceSize );
    secureZero( random_words, sizeof( random_words ) );
  }

  DerivedKey key;
  if( !deriveKey( password, data + c_offsetSalt, c_kdfArgon2id, cost_byte, m_argon2MemoryKib, key ) )
  {
    secureZero( blob );
    qCWarning( lcCore ) << "SecurityManager: Argon2id key derivation failed";
    return {};
  }

  quint8* const ciphertext = data + c_headerSize;
  quint8* const tag = ciphertext + buffer.size();

  const bool ok = AesGcm::encrypt( key.cipherKey, data + c_offsetNonce,
                                  data, c_headerSize,
                                  reinterpret_cast<const quint8*>( buffer.constData() ), buffer.size(),
                                  ciphertext, tag );

  if( !ok )
  {
    secureZero( blob );
    qCWarning( lcCore ) << "SecurityManager: encryption failed";
    return {};
  }

  return blob;
}

bool SecurityManager::isArgon2idBlob( const QByteArray& blob ) noexcept
{
  return blob.size() >= c_overhead
      && std::memcmp( blob.constData(), c_magic, sizeof( c_magic ) ) == 0
      && static_cast<quint8>( blob.at( c_offsetVersion ) ) == c_formatVersion
      && static_cast<quint8>( blob.at( c_offsetKdf ) ) == c_kdfArgon2id;
}

SecurityManager::PasswordBlobFormat SecurityManager::classifyPasswordBlob( const QByteArray& blob ) noexcept
{
  if( blob.size() <= c_offsetVersion || std::memcmp( blob.constData(), c_magic, sizeof( c_magic ) ) != 0 )
    return PasswordBlobFormat::Foreign;

  const quint8 version = static_cast<quint8>( blob.at( c_offsetVersion ) );
  if( version > c_formatVersion )
    return PasswordBlobFormat::Newer; // a later layout: nothing past the version byte is ours to read
  if( version < c_formatVersion || blob.size() < c_overhead )
    return PasswordBlobFormat::Foreign;

  const quint8* const data = reinterpret_cast<const quint8*>( blob.constData() );
  const quint8 kdf = data[ c_offsetKdf ];
  const quint8 cost_byte = data[ c_offsetCostByte ];
  const quint32 cost_word = load32be( data + c_offsetCostWord );
  if( ( kdf != c_kdfPbkdf2HmacSha256 && kdf != c_kdfArgon2id ) || data[ c_offsetCipher ] != c_cipherAes256Gcm )
    return PasswordBlobFormat::Newer;
  if( kdf == c_kdfPbkdf2HmacSha256 )
  {
    if( cost_byte != 0 || cost_word > c_maxKdfIterations )
      return PasswordBlobFormat::Newer;
    return cost_word == 0 ? PasswordBlobFormat::Foreign : PasswordBlobFormat::Ours;
  }
  const quint32 time_cost = cost_byte >> 4;
  const quint32 lanes = cost_byte & 0x0f;
  if( cost_word > Argon2id::c_maxMemoryKib )
    return PasswordBlobFormat::Newer;
  if( time_cost == 0 || lanes == 0 || cost_word < 8 * lanes )
    return PasswordBlobFormat::Foreign;
  return PasswordBlobFormat::Ours;
}

QByteArray SecurityManager::encryptForDatabase( const QByteArray& buffer, const QByteArray& password, const QByteArray& salt,
                                               quint8 context_format, const QByteArray& context ) const
{
  if( password.isEmpty() )
  {
    qCWarning( lcDatabase ) << "SecurityManager: password cannot be empty";
    return {};
  }

  if( salt.size() != c_saltSize )
  {
    qCWarning( lcDatabase ) << "SecurityManager: database salt must be exactly" << c_saltSize << "bytes";
    return {};
  }

  QByteArray blob( c_databaseOverhead + buffer.size(), Qt::Uninitialized );
  quint8* const data = reinterpret_cast<quint8*>( blob.data() );

  std::memcpy( data, c_magic, sizeof( c_magic ) );
  data[ c_offsetVersion ]  = c_databaseFormatVersion;
  data[ c_offsetKdf ]      = c_kdfPbkdf2HmacSha256;
  data[ c_offsetCipher ]   = c_cipherAes256Gcm;
  data[ c_offsetCostByte ] = 0;
  store32be( data + c_offsetCostWord, m_kdfIterations );
  data[ c_offsetContextFormat ] = context_format;

  // Caller-supplied, not random -- the whole point: reusing the same salt on
  // every call means deriveKey()'s own cache turns every call after the
  // first into a plain AES-GCM cost, not a fresh PBKDF2 derivation.
  std::memcpy( data + c_offsetSalt, salt.constData(), c_saltSize );

  {
    // The nonce still must be fresh and random on every call, even though
    // the salt (and therefore the derived key) is fixed -- GCM's security
    // guarantee depends on never reusing a nonce under the same key. A
    // 96-bit random nonce has negligible collision probability at any
    // realistic number of rows.
    constexpr int c_random_words = c_nonceSize / static_cast<int>( sizeof( quint32 ) );
    quint32 random_words[ c_random_words ];
    QRandomGenerator::system()->fillRange( random_words, c_random_words );
    std::memcpy( data + c_offsetNonce, random_words, c_nonceSize );
    secureZero( random_words, sizeof( random_words ) );
  }

  DerivedKey key;
  if( !deriveKey( password, data + c_offsetSalt, c_kdfPbkdf2HmacSha256, 0, m_kdfIterations, key ) )
  {
    secureZero( blob );
    qCWarning( lcDatabase ) << "SecurityManager: database key derivation failed";
    return {};
  }

  // The additional data: the header, then the place -- never stored, built again by the reader.
  QByteArray additional_data( reinterpret_cast<const char*>( data ), c_databaseHeaderSize );
  additional_data.append( context );

  quint8* const ciphertext = data + c_databaseHeaderSize;
  quint8* const tag = ciphertext + buffer.size();

  const bool ok = AesGcm::encrypt( key.cipherKey, data + c_offsetNonce,
                                  reinterpret_cast<const quint8*>( additional_data.constData() ), static_cast<int>( additional_data.size() ),
                                  reinterpret_cast<const quint8*>( buffer.constData() ), buffer.size(),
                                  ciphertext, tag );

  if( !ok )
  {
    secureZero( blob );
    qCWarning( lcDatabase ) << "SecurityManager: database encryption failed";
    return {};
  }

  return blob;
}

std::optional<quint8> SecurityManager::databaseContextFormatOf( const QByteArray& blob ) noexcept
{
  if( blob.size() < c_databaseOverhead || std::memcmp( blob.constData(), c_magic, sizeof( c_magic ) ) != 0
      || static_cast<quint8>( blob.at( c_offsetVersion ) ) != c_databaseFormatVersion )
    return std::nullopt;
  return static_cast<quint8>( blob.at( c_offsetContextFormat ) );
}

SecurityManager::DatabaseBlobFormat SecurityManager::classifyDatabaseBlob( const QByteArray& blob, quint8 known_context_format ) noexcept
{
  if( blob.size() <= c_offsetVersion || std::memcmp( blob.constData(), c_magic, sizeof( c_magic ) ) != 0 )
    return DatabaseBlobFormat::Foreign;

  const quint8 version = static_cast<quint8>( blob.at( c_offsetVersion ) );
  if( version > c_databaseFormatVersion )
    return DatabaseBlobFormat::Newer; // a later layout: nothing past the version byte is ours to read
  if( version < c_databaseFormatVersion )
    return DatabaseBlobFormat::Older;
  if( blob.size() < c_databaseOverhead )
    return DatabaseBlobFormat::Foreign;

  const quint8* const data = reinterpret_cast<const quint8*>( blob.constData() );
  const quint32 cost_word = load32be( data + c_offsetCostWord );
  if( data[ c_offsetContextFormat ] > known_context_format || data[ c_offsetKdf ] != c_kdfPbkdf2HmacSha256 || data[ c_offsetCipher ] != c_cipherAes256Gcm
      || data[ c_offsetCostByte ] != 0 || cost_word > c_maxKdfIterations )
    return DatabaseBlobFormat::Newer;
  if( cost_word == 0 )
    return DatabaseBlobFormat::Foreign;
  if( data[ c_offsetContextFormat ] == 0 )
    return DatabaseBlobFormat::Older;
  return DatabaseBlobFormat::Ours;
}

QByteArray SecurityManager::decryptForDatabase(const QByteArray& encrypted_buffer, const QByteArray& password, const QByteArray& context ) const
{
  if( password.isEmpty() )
  {
    qCWarning( lcDatabase ) << "SecurityManager: password cannot be empty";
    return {};
  }

  if( !databaseContextFormatOf( encrypted_buffer ).has_value() )
  {
    qCWarning( lcDatabase ) << "SecurityManager: not a database value of this format (too short, another magic, or another version)";
    return {};
  }

  const quint8* const data = reinterpret_cast<const quint8*>( encrypted_buffer.constData() );
  const quint32 cost_word = load32be( data + c_offsetCostWord );
  if( data[ c_offsetKdf ] != c_kdfPbkdf2HmacSha256 || data[ c_offsetCipher ] != c_cipherAes256Gcm || data[ c_offsetCostByte ] != 0
      || cost_word == 0 || cost_word > c_maxKdfIterations )
  {
    qCWarning( lcDatabase ) << "SecurityManager: unsupported database value parameters";
    return {};
  }

  DerivedKey key;
  if( !deriveKey( password, data + c_offsetSalt, c_kdfPbkdf2HmacSha256, 0, cost_word, key ) )
  {
    qCWarning( lcDatabase ) << "SecurityManager: database key derivation failed";
    return {};
  }

  QByteArray additional_data( reinterpret_cast<const char*>( data ), c_databaseHeaderSize );
  additional_data.append( context );

  const qsizetype ciphertext_size = encrypted_buffer.size() - c_databaseOverhead;
  const quint8* const ciphertext = data + c_databaseHeaderSize;
  const quint8* const tag = ciphertext + ciphertext_size;
  QByteArray plaintext( ciphertext_size, Qt::Uninitialized );
  const bool ok = AesGcm::decrypt( key.cipherKey, data + c_offsetNonce,
                                  reinterpret_cast<const quint8*>( additional_data.constData() ), static_cast<int>( additional_data.size() ),
                                  ciphertext, ciphertext_size, tag,
                                  reinterpret_cast<quint8*>( plaintext.data() ) );
  if( !ok )
  {
    secureZero( plaintext );
    qCDebug( lcDatabase ) << "SecurityManager: a database value failed authentication -- another password, a modified byte, or another place";
    return {};
  }
  return plaintext;
}

QByteArray SecurityManager::decryptBuffer( const QByteArray& encrypted_buffer,
                                          const QByteArray& password ) const
{
  if( password.isEmpty() )
  {
    qCWarning( lcNetwork ) << "SecurityManager: password cannot be empty";
    return {};
  }

  if( encrypted_buffer.size() < c_overhead )
  {
    qCWarning( lcNetwork ) << "SecurityManager: encrypted buffer size is invalid or too short";
    return {};
  }

  const quint8* const data = reinterpret_cast<const quint8*>( encrypted_buffer.constData() );

  if( std::memcmp( data, c_magic, sizeof( c_magic ) ) != 0 )
  {
    qCWarning( lcNetwork ) << "SecurityManager: invalid magic header in encrypted blob";
    return {};
  }

  const quint8 kdf = data[ c_offsetKdf ];
  const quint8 cost_byte = data[ c_offsetCostByte ];
  if( data[ c_offsetVersion ] != c_formatVersion ||
      ( kdf != c_kdfPbkdf2HmacSha256 && kdf != c_kdfArgon2id ) ||
      data[ c_offsetCipher ] != c_cipherAes256Gcm ||
      ( kdf == c_kdfPbkdf2HmacSha256 && cost_byte != 0 ) )
  {
    qCWarning( lcNetwork ) << "SecurityManager: unsupported version or algorithm parameters";
    return {};
  }

  const qsizetype ciphertext_size = encrypted_buffer.size() - c_overhead;
  if( ciphertext_size < 0 )
  {
    qCWarning( lcNetwork ) << "SecurityManager: invalid ciphertext payload size";
    return {};
  }

  // Refused on inspection, never attempted: a header asking for four
  // billion iterations or a gigabyte too many is a file that wants the
  // reader stuck, not a key.
  const quint32 cost_word = load32be( data + c_offsetCostWord );
  if( kdf == c_kdfPbkdf2HmacSha256 && ( cost_word == 0 || cost_word > c_maxKdfIterations ) )
  {
    qCWarning( lcNetwork ) << "SecurityManager: iteration count out of accepted bounds";
    return {};
  }
  const quint32 time_cost = cost_byte >> 4;
  const quint32 lanes = cost_byte & 0x0f;
  if( kdf == c_kdfArgon2id && ( time_cost == 0 || lanes == 0 || cost_word < 8 * lanes || cost_word > Argon2id::c_maxMemoryKib ) )
  {
    qCWarning( lcNetwork ) << "SecurityManager: Argon2id cost out of accepted bounds";
    return {};
  }

  DerivedKey key;
  if( !deriveKey( password, data + c_offsetSalt, kdf, cost_byte, cost_word, key ) )
  {
    qCWarning( lcNetwork ) << "SecurityManager: key derivation failed";
    return {};
  }

  const quint8* const ciphertext = data + c_headerSize;
  const quint8* const tag = ciphertext + ciphertext_size;

  QByteArray plaintext( ciphertext_size, Qt::Uninitialized );

  const bool ok = AesGcm::decrypt( key.cipherKey, data + c_offsetNonce,
                                  data, c_headerSize,
                                  ciphertext, ciphertext_size, tag,
                                  reinterpret_cast<quint8*>( plaintext.data() ) );

  if( !ok )
  {
    secureZero( plaintext );
    qCWarning( lcNetwork ) << "SecurityManager: authentication failed (wrong password or modified data)";
    return {};
  }

  return plaintext;
}

//////////////////////////////////////////////////////////////////////
// raw key based encryption and decryption
//////////////////////////////////////////////////////////////////////

QByteArray SecurityManager::encryptTextWithKey( const QString& text,
                                                const QByteArray& key ) const
{
  return encryptBufferWithKey( text.toUtf8(), key );
}

QString SecurityManager::decryptTextWithKey( const QByteArray& encrypted_array,
                                             const QByteArray& key ) const
{
  const QByteArray plaintext = decryptBufferWithKey( encrypted_array, key );
  if( plaintext.isNull() )
  {
    return QString();
  }

  return plaintext.isEmpty() ? QStringLiteral( "" )
                             : QString::fromUtf8( plaintext );
}

QByteArray SecurityManager::encryptBufferWithKey( const QByteArray& buffer,
                                                  const QByteArray& key,
                                                  const QByteArray& associated_data ) const
{
  if( key.size() != c_keySize )
  {
    qCWarning( lcNetwork ) << "SecurityManager: session key must be exactly" << c_keySize << "bytes";
    return {};
  }

  QByteArray blob( c_keyOverhead + buffer.size(), Qt::Uninitialized );
  quint8* const data = reinterpret_cast<quint8*>( blob.data() );

  data[ c_keyOffsetVersion ] = associated_data.isEmpty() ? c_keyFormatVersion : c_keyFormatVersionWithAad;

  {
    // Words filled apart and copied in, as the password blobs do: a
    // QByteArray's bytes promise no quint32 alignment.
    quint32 nonce_words[ c_nonceSize / static_cast<int>( sizeof( quint32 ) ) ];
    QRandomGenerator::system()->fillRange( nonce_words );
    std::memcpy( data + c_keyOffsetNonce, nonce_words, c_nonceSize );
  }

  quint8* const ciphertext = data + c_keyHeaderSize;
  quint8* const tag = ciphertext + buffer.size();

  // The header, then the caller's associated data: both authenticated, neither encrypted.
  QByteArray aad( reinterpret_cast<const char*>( data ), c_keyHeaderSize );
  aad += associated_data;
  const bool ok = AesGcm::encrypt( reinterpret_cast<const quint8*>( key.constData() ),
                                  data + c_keyOffsetNonce,
                                  reinterpret_cast<const quint8*>( aad.constData() ), aad.size(),
                                  reinterpret_cast<const quint8*>( buffer.constData() ), buffer.size(),
                                  ciphertext, tag );

  if( !ok )
  {
    secureZero( blob );
    qCWarning( lcNetwork ) << "SecurityManager: keyed encryption failed";
    return {};
  }

  return blob;
}

QByteArray SecurityManager::decryptBufferWithKey( const QByteArray& encrypted_buffer,
                                                  const QByteArray& key,
                                                  const QByteArray& associated_data ) const
{
  if( key.size() != c_keySize )
  {
    qCWarning( lcNetwork ) << "SecurityManager: session key must be exactly" << c_keySize << "bytes";
    return {};
  }

  if( encrypted_buffer.size() < c_keyOverhead )
  {
    qCWarning( lcNetwork ) << "SecurityManager: keyed encrypted buffer size is invalid or too short";
    return {};
  }

  const quint8* const data = reinterpret_cast<const quint8*>( encrypted_buffer.constData() );

  if( data[ c_keyOffsetVersion ] != ( associated_data.isEmpty() ? c_keyFormatVersion : c_keyFormatVersionWithAad ) )
  {
    qCWarning( lcNetwork ) << "SecurityManager: unsupported keyed blob version";
    return {};
  }

  const qsizetype ciphertext_size = encrypted_buffer.size() - c_keyOverhead;
  if( ciphertext_size < 0 )
  {
    qCWarning( lcNetwork ) << "SecurityManager: invalid keyed ciphertext payload size";
    return {};
  }

  const quint8* const ciphertext = data + c_keyHeaderSize;
  const quint8* const tag = ciphertext + ciphertext_size;

  QByteArray plaintext( ciphertext_size, Qt::Uninitialized );

  QByteArray aad( reinterpret_cast<const char*>( data ), c_keyHeaderSize );
  aad += associated_data;
  const bool ok = AesGcm::decrypt( reinterpret_cast<const quint8*>( key.constData() ),
                                  data + c_keyOffsetNonce,
                                  reinterpret_cast<const quint8*>( aad.constData() ), aad.size(),
                                  ciphertext, ciphertext_size, tag,
                                  reinterpret_cast<quint8*>( plaintext.data() ) );

  if( !ok )
  {
    secureZero( plaintext );
    qCWarning( lcNetwork ) << "SecurityManager: keyed authentication failed (wrong key or modified data)";
    return {};
  }

  return plaintext;
}
