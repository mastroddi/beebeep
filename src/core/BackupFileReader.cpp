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

#include "BackupFileReader.h"
#include "Argon2id.h"
#include "BackupChunkSeal.h"
#include "BackupEntryKind.h"
#include "BackupFileFormat.h"
#include "Log.h"

#include <QIODevice>
#include <QtEndian>

#include <openssl/crypto.h>

namespace
{

/** The file key's size: AES-256. */
constexpr int c_fileKeyBytes = 32;

/** Bytes of a sealed header's key derivation: the salt and three quint32 costs. */
constexpr int c_sealedFieldBytes = BackupFileFormat::c_saltSize + 3 * 4;

/** Bytes of an entry header before its name: kind and the name's byte count. */
constexpr int c_entryHeadBytes = 1 + 4;

} // anonymous namespace

BackupFileReader::BackupFileReader( QIODevice* device )
  : mp_device( device )
{
}

BackupFileReader::~BackupFileReader() = default;

BackupFileFailure BackupFileReader::fail( BackupFileFailure failure )
{
  m_failed = true;
  return failure;
}

bool BackupFileReader::readExact( qint64 size, QByteArray* bytes, bool to_digest )
{
  if( mp_device == nullptr || size < 0 )
    return false;
  *bytes = mp_device->read( size );
  if( bytes->size() != size )
    return false;
  if( to_digest )
    m_digest.addData( *bytes );
  return true;
}

bool BackupFileReader::isSealed() const noexcept
{
  return m_sealed;
}

BackupFileFailure BackupFileReader::readHeader()
{
  if( m_failed || m_headerRead )
    return fail( BackupFileFailure::Damaged );

  QByteArray magic;
  if( !readExact( BackupFileFormat::c_magicSize, &magic ) || magic != QByteArrayView( BackupFileFormat::c_magic, BackupFileFormat::c_magicSize ) )
    return fail( BackupFileFailure::NotABackup );
  QByteArray fixed;
  if( !readExact( 1 + 1 + 2, &fixed ) )
    return fail( BackupFileFailure::Damaged ); // a backup's beginning, cut short
  const QByteArray head = magic + fixed;

  const uchar* data = reinterpret_cast<const uchar*>( head.constData() ) + BackupFileFormat::c_magicSize;
  const quint8 version = data[ 0 ];
  const quint8 flags = data[ 1 ];
  const quint16 header_size = qFromBigEndian<quint16>( data + 2 );
  if( version == 0 )
    return fail( BackupFileFailure::NotABackup );
  if( version > BackupFileFormat::c_formatVersion )
    return fail( BackupFileFailure::NewerFormat );

  m_sealed = ( flags & BackupFileFormat::c_flagSealed ) != 0;
  const int known_size = BackupFileFormat::c_minHeaderBytes + ( m_sealed ? c_sealedFieldBytes : 0 );
  if( header_size < known_size || header_size > BackupFileFormat::c_maxHeaderBytes )
    return fail( BackupFileFailure::Damaged );

  QByteArray rest;
  if( !readExact( header_size - head.size(), &rest ) )
    return fail( BackupFileFailure::Damaged );
  m_header = head + rest;

  const uchar* field = reinterpret_cast<const uchar*>( rest.constData() );
  m_chunkBytes = qFromBigEndian<quint32>( field );
  if( m_chunkBytes == 0 || m_chunkBytes > BackupFileFormat::c_maxChunkBytes )
    return fail( BackupFileFailure::Damaged );
  if( m_sealed )
  {
    field += 4;
    m_salt = QByteArray( reinterpret_cast<const char*>( field ), BackupFileFormat::c_saltSize );
    field += BackupFileFormat::c_saltSize;
    m_timeCost = qFromBigEndian<quint32>( field );
    m_memoryKib = qFromBigEndian<quint32>( field + 4 );
    m_lanes = qFromBigEndian<quint32>( field + 8 );
    if( m_timeCost == 0 || m_timeCost > Argon2id::c_maxTimeCost || m_lanes == 0 || m_lanes > Argon2id::c_maxLanes
        || m_memoryKib < 8 * m_lanes || m_memoryKib > Argon2id::c_maxMemoryKib )
      return fail( BackupFileFailure::Damaged );
  }
  // Fields past these are a later build's: inside the size, skipped, and bound by the password check.
  if( m_sealed && !readExact( BackupChunkSeal::c_overhead, &m_passwordCheck ) )
    return fail( BackupFileFailure::Damaged );

  m_headerRead = true;
  return BackupFileFailure::None;
}

BackupFileFailure BackupFileReader::open( const QString& password )
{
  if( m_failed || !m_headerRead || m_opened )
    return fail( BackupFileFailure::Damaged );

  if( m_sealed )
  {
    QByteArray password_bytes = BackupFileFormat::passwordBytes( password );
    if( password_bytes.isEmpty() )
      return BackupFileFailure::WrongPassword;

    QByteArray key( c_fileKeyBytes, Qt::Uninitialized );
    const bool derived = Argon2id::derive( password_bytes, m_salt, m_timeCost, m_memoryKib, m_lanes, reinterpret_cast<quint8*>( key.data() ), key.size() );
    OPENSSL_cleanse( password_bytes.data(), static_cast<std::size_t>( password_bytes.size() ) );
    auto seal = derived ? std::make_unique<BackupChunkSeal>( key ) : nullptr;
    OPENSSL_cleanse( key.data(), static_cast<std::size_t>( key.size() ) );
    if( seal == nullptr || !seal->isValid() )
      return fail( BackupFileFailure::Damaged );

    QByteArray nothing;
    if( !seal->open( BackupFileFormat::c_passwordCheckIndex, 0, m_header, true, m_passwordCheck, &nothing ) )
      return BackupFileFailure::WrongPassword; // not final: the person may type it again
    mp_seal = std::move( seal );
  }
  m_opened = true;

  quint8 kind = 0;
  quint64 length = 0;
  const BackupFileFailure entry_failure = nextEntry( &kind, &length );
  if( entry_failure != BackupFileFailure::None )
    return entry_failure;
  if( kind != quint8( BackupEntryKind::Info ) || length > BackupFileFormat::c_maxInfoBytes )
    return fail( BackupFileFailure::Damaged );

  QByteArray info_bytes;
  while( !atEntryEnd() )
  {
    QByteArray chunk;
    const BackupFileFailure chunk_failure = readChunk( &chunk );
    if( chunk_failure != BackupFileFailure::None )
      return chunk_failure;
    info_bytes += chunk;
  }
  bool ok = false;
  m_info = BackupInfoPayload::fromByteArray( info_bytes, &ok );
  if( !ok )
    return fail( BackupFileFailure::Damaged );
  return BackupFileFailure::None;
}

quint64 BackupFileReader::chunkCount() const noexcept
{
  // Every entry has at least one chunk, its last; counted without an addition that could wrap.
  return m_entryLength == 0 ? 1 : m_entryLength / m_chunkBytes + ( m_entryLength % m_chunkBytes != 0 ? 1 : 0 );
}

bool BackupFileReader::atEntryEnd() const noexcept
{
  return m_entryIndex < 0 || m_chunkIndex >= chunkCount();
}

BackupFileFailure BackupFileReader::nextEntry( quint8* kind, quint64* length )
{
  if( m_failed || !m_opened || m_ended )
    return fail( BackupFileFailure::Damaged );

  while( !atEntryEnd() )
  {
    QByteArray skipped;
    const BackupFileFailure skip_failure = readChunk( &skipped );
    if( skip_failure != BackupFileFailure::None )
      return skip_failure;
  }

  QByteArray head;
  if( !readExact( c_entryHeadBytes, &head ) )
    return fail( BackupFileFailure::Damaged );
  const quint8 entry_kind = quint8( head.at( 0 ) );
  const quint32 name_bytes = qFromBigEndian<quint32>( reinterpret_cast<const uchar*>( head.constData() ) + 1 );
  if( name_bytes % 2 != 0 || name_bytes > quint32( BackupFileFormat::c_maxNameChars * 2 ) )
    return fail( BackupFileFailure::Damaged );
  QByteArray tail;
  if( !readExact( qint64( name_bytes ) + 8, &tail ) )
    return fail( BackupFileFailure::Damaged );

  m_entryHeader = head + tail;
  m_entryLength = qFromBigEndian<quint64>( reinterpret_cast<const uchar*>( tail.constData() ) + name_bytes );
  if( m_entryLength > BackupFileFormat::c_maxEntryBytes )
    return fail( BackupFileFailure::Damaged );
  m_chunkIndex = 0;
  ++m_entryIndex;
  if( m_entryIndex > qint64( BackupFileFormat::c_passwordCheckIndex ) - 1 )
    return fail( BackupFileFailure::Damaged );
  *kind = entry_kind;
  *length = m_entryLength;

  if( entry_kind != quint8( BackupEntryKind::End ) )
    return BackupFileFailure::None;

  // The End: its last tag, or the digest of every byte before its content; then nothing.
  if( mp_seal != nullptr )
  {
    QByteArray empty;
    if( m_entryLength != 0 || readChunk( &empty ) != BackupFileFailure::None )
      return fail( BackupFileFailure::Damaged );
  }
  else
  {
    const QByteArray expected = m_digest.result();
    QByteArray digest;
    if( m_entryLength != BackupFileFormat::c_digestBytes || !readExact( qint64( BackupFileFormat::c_digestBytes ), &digest, false ) || digest != expected )
      return fail( BackupFileFailure::Damaged );
    m_chunkIndex = chunkCount();
  }
  if( !mp_device->read( 1 ).isEmpty() )
    return fail( BackupFileFailure::Damaged );
  m_ended = true;
  return BackupFileFailure::None;
}

BackupFileFailure BackupFileReader::readChunk( QByteArray* content )
{
  content->clear();
  if( m_failed || !m_opened || m_entryIndex < 0 )
    return fail( BackupFileFailure::Damaged );
  if( atEntryEnd() )
    return BackupFileFailure::None;

  const quint64 offset = m_chunkIndex * m_chunkBytes;
  const qint64 content_size = qint64( std::min<quint64>( m_chunkBytes, m_entryLength - offset ) );
  const bool last_chunk = m_chunkIndex + 1 == chunkCount();
  QByteArray bytes;
  if( !readExact( content_size + ( mp_seal != nullptr ? BackupChunkSeal::c_overhead : 0 ), &bytes ) )
    return fail( BackupFileFailure::Damaged );
  if( mp_seal != nullptr )
  {
    if( !mp_seal->open( quint32( m_entryIndex ), m_chunkIndex, m_entryHeader, last_chunk, bytes, content ) )
      return fail( BackupFileFailure::Damaged );
  }
  else
  {
    *content = bytes;
  }
  ++m_chunkIndex;
  return BackupFileFailure::None;
}
