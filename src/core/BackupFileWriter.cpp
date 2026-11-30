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

#include "BackupFileWriter.h"
#include "Argon2id.h"
#include "BackupChunkSeal.h"
#include "BackupFileFormat.h"
#include "BackupInfoPayload.h"
#include "Log.h"
#include "SecurityManager.h"

#include <QDataStream>
#include <QIODevice>
#include <QtEndian>

#include <openssl/crypto.h>
#include <openssl/rand.h>

namespace
{

/** The file key's size: AES-256. */
constexpr int c_fileKeyBytes = 32;

} // anonymous namespace

BackupFileWriter::BackupFileWriter( QIODevice* device )
  : mp_device( device ),
    m_timeCost( SecurityManager::c_defaultArgon2TimeCost ),
    m_memoryKib( SecurityManager::c_defaultArgon2MemoryKib ),
    m_lanes( SecurityManager::c_defaultArgon2Lanes ),
    m_chunkBytes( BackupFileFormat::c_chunkBytes )
{
}

BackupFileWriter::~BackupFileWriter()
{
  if( !m_pending.isEmpty() )
    OPENSSL_cleanse( m_pending.data(), static_cast<std::size_t>( m_pending.size() ) );
}

void BackupFileWriter::setKeyDerivation( const QByteArray& salt, quint32 time_cost, quint32 memory_kib, quint32 lanes )
{
  m_salt = salt;
  m_timeCost = time_cost;
  m_memoryKib = memory_kib;
  m_lanes = lanes;
}

void BackupFileWriter::setChunkBytes( quint32 chunk_bytes )
{
  m_chunkBytes = chunk_bytes;
}

bool BackupFileWriter::isSealed() const noexcept
{
  return mp_seal != nullptr;
}

bool BackupFileWriter::fail()
{
  m_state = State::Failed;
  return false;
}

bool BackupFileWriter::writeRaw( const QByteArray& bytes )
{
  if( mp_device == nullptr || mp_device->write( bytes ) != bytes.size() )
  {
    qCWarning( lcDatabase ) << "BackupFileWriter could not write the file";
    return false;
  }
  m_digest.addData( bytes );
  return true;
}

bool BackupFileWriter::begin( const QString& password, const BackupInfoPayload& info )
{
  if( m_state != State::NotBegun )
    return false;
  if( m_chunkBytes == 0 || m_chunkBytes > BackupFileFormat::c_maxChunkBytes )
    return fail();

  QByteArray password_bytes = BackupFileFormat::passwordBytes( password );
  const bool sealed = !password_bytes.isEmpty();

  QByteArray header;
  {
    QDataStream stream( &header, QIODevice::WriteOnly );
    stream.setByteOrder( QDataStream::BigEndian );
    stream.setVersion( QDataStream::Qt_6_0 );
    stream.writeRawData( BackupFileFormat::c_magic, BackupFileFormat::c_magicSize );
    stream << BackupFileFormat::c_formatVersion << quint8( sealed ? BackupFileFormat::c_flagSealed : 0 ) << quint16( 0 ) << m_chunkBytes;
    if( sealed )
    {
      if( m_salt.isEmpty() )
      {
        m_salt = QByteArray( BackupFileFormat::c_saltSize, Qt::Uninitialized );
        if( RAND_bytes( reinterpret_cast<unsigned char*>( m_salt.data() ), BackupFileFormat::c_saltSize ) != 1 )
          return fail();
      }
      if( m_salt.size() != BackupFileFormat::c_saltSize )
        return fail();
      stream.writeRawData( m_salt.constData(), m_salt.size() );
      stream << m_timeCost << m_memoryKib << m_lanes;
    }
  }
  qToBigEndian( quint16( header.size() ), reinterpret_cast<uchar*>( header.data() ) + BackupFileFormat::c_magicSize + 2 );

  if( sealed )
  {
    QByteArray key( c_fileKeyBytes, Qt::Uninitialized );
    const bool derived = Argon2id::derive( password_bytes, m_salt, m_timeCost, m_memoryKib, m_lanes, reinterpret_cast<quint8*>( key.data() ), key.size() );
    OPENSSL_cleanse( password_bytes.data(), static_cast<std::size_t>( password_bytes.size() ) );
    if( derived )
      mp_seal = std::make_unique<BackupChunkSeal>( key );
    OPENSSL_cleanse( key.data(), static_cast<std::size_t>( key.size() ) );
    if( mp_seal == nullptr || !mp_seal->isValid() )
    {
      qCWarning( lcDatabase ) << "BackupFileWriter could not derive the file's key";
      return fail();
    }
  }

  if( !writeRaw( header ) )
    return fail();
  if( sealed && !writeRaw( mp_seal->seal( BackupFileFormat::c_passwordCheckIndex, 0, header, true, QByteArray() ) ) )
    return fail();

  m_state = State::Open;
  const QByteArray info_bytes = info.toByteArray();
  if( !startEntry( BackupEntryKind::Info, quint64( info_bytes.size() ) ) || !write( info_bytes ) || !endEntry() )
    return fail();
  return true;
}

bool BackupFileWriter::beginEntry( BackupEntryKind kind, quint64 length )
{
  if( kind == BackupEntryKind::End || kind == BackupEntryKind::Info || BackupFileFormat::entryName( kind ).isEmpty() || length > BackupFileFormat::c_maxEntryBytes )
    return false;
  return startEntry( kind, length );
}

bool BackupFileWriter::startEntry( BackupEntryKind kind, quint64 length )
{
  if( m_state != State::Open )
    return false;

  m_entryHeader = BackupFileFormat::entryHeader( quint8( kind ), BackupFileFormat::entryName( kind ), length );
  if( !writeRaw( m_entryHeader ) )
    return fail();

  m_entryLength = length;
  m_entryWritten = 0;
  m_chunkIndex = 0;
  m_pending.clear();
  m_state = State::InEntry;
  return true;
}

bool BackupFileWriter::write( const QByteArray& bytes )
{
  if( m_state != State::InEntry || quint64( bytes.size() ) > m_entryLength - m_entryWritten )
    return false;

  qsizetype offset = 0;
  while( offset < bytes.size() )
  {
    const qsizetype take = std::min<qsizetype>( bytes.size() - offset, qsizetype( m_chunkBytes ) - m_pending.size() );
    m_pending.append( bytes.constData() + offset, take );
    offset += take;
    m_entryWritten += quint64( take );
    // A full chunk goes now unless it may be the last: that one waits for endEntry().
    if( m_pending.size() == qsizetype( m_chunkBytes ) && m_entryWritten < m_entryLength && !flushChunk( false ) )
      return fail();
  }
  return true;
}

bool BackupFileWriter::flushChunk( bool last_chunk )
{
  bool written = false;
  if( mp_seal != nullptr )
  {
    const QByteArray sealed = mp_seal->seal( m_entryIndex, m_chunkIndex, m_entryHeader, last_chunk, m_pending );
    written = !sealed.isNull() && writeRaw( sealed ); // never null when sealed, even for empty content: the tag
  }
  else
  {
    written = writeRaw( m_pending ); // an empty entry's one chunk is no bytes at all
  }
  if( !m_pending.isEmpty() )
    OPENSSL_cleanse( m_pending.data(), static_cast<std::size_t>( m_pending.size() ) );
  m_pending.clear();
  if( !written )
    return false;
  ++m_chunkIndex;
  return true;
}

bool BackupFileWriter::endEntry()
{
  if( m_state != State::InEntry || m_entryWritten != m_entryLength )
    return false;
  if( !flushChunk( true ) )
    return fail();
  ++m_entryIndex;
  m_state = State::Open;
  return true;
}

bool BackupFileWriter::finish()
{
  if( m_state != State::Open )
    return false;

  const bool sealed = mp_seal != nullptr;
  m_entryHeader = BackupFileFormat::entryHeader( quint8( BackupEntryKind::End ), QString(), sealed ? 0 : BackupFileFormat::c_digestBytes );
  if( !writeRaw( m_entryHeader ) )
    return fail();

  if( sealed )
  {
    m_chunkIndex = 0;
    if( !flushChunk( true ) )
      return fail();
  }
  else
  {
    const QByteArray digest = m_digest.result(); // every byte before it, the End's header included
    if( mp_device->write( digest ) != digest.size() )
      return fail();
  }
  m_state = State::Finished;
  return true;
}
