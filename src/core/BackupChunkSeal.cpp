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

#include "BackupChunkSeal.h"
#include "AesGcm.h"

#include <QtEndian>

#include <openssl/crypto.h>

namespace
{

static_assert( BackupChunkSeal::c_overhead == AesGcm::c_tagSize );
static_assert( BackupChunkSeal::c_nonceSize == AesGcm::c_nonceSize );

/** @brief The associated data: the entry's header and the last-chunk mark. */
QByteArray associatedData( const QByteArray& entry_header, bool last_chunk )
{
  QByteArray data = entry_header;
  data.append( char( last_chunk ? 1 : 0 ) );
  return data;
}

} // anonymous namespace

BackupChunkSeal::BackupChunkSeal( const QByteArray& file_key )
{
  if( file_key.size() == AesGcm::c_keySize )
    m_key = QByteArray( file_key.constData(), file_key.size() ); // a deep copy: wiped alone
}

BackupChunkSeal::~BackupChunkSeal()
{
  if( !m_key.isEmpty() )
    OPENSSL_cleanse( m_key.data(), static_cast<std::size_t>( m_key.size() ) );
}

bool BackupChunkSeal::isValid() const noexcept
{
  return m_key.size() == AesGcm::c_keySize;
}

QByteArray BackupChunkSeal::nonce( quint32 entry_index, quint64 chunk_index )
{
  QByteArray bytes( c_nonceSize, Qt::Uninitialized );
  uchar* const data = reinterpret_cast<uchar*>( bytes.data() );
  qToBigEndian( entry_index, data );
  qToBigEndian( chunk_index, data + sizeof( quint32 ) );
  return bytes;
}

QByteArray BackupChunkSeal::seal( quint32 entry_index, quint64 chunk_index, const QByteArray& entry_header, bool last_chunk, const QByteArray& content ) const
{
  if( !isValid() || content.size() > c_maxContentBytes )
    return QByteArray();

  const QByteArray nonce_bytes = nonce( entry_index, chunk_index );
  const QByteArray associated = associatedData( entry_header, last_chunk );
  QByteArray sealed( content.size() + c_overhead, Qt::Uninitialized );
  quint8* const data = reinterpret_cast<quint8*>( sealed.data() );
  if( !AesGcm::encrypt( reinterpret_cast<const quint8*>( m_key.constData() ), reinterpret_cast<const quint8*>( nonce_bytes.constData() ),
                        reinterpret_cast<const quint8*>( associated.constData() ), static_cast<int>( associated.size() ),
                        reinterpret_cast<const quint8*>( content.constData() ), content.size(), data, data + content.size() ) )
    return QByteArray();
  return sealed;
}

bool BackupChunkSeal::open( quint32 entry_index, quint64 chunk_index, const QByteArray& entry_header, bool last_chunk, const QByteArray& sealed, QByteArray* content ) const
{
  Q_ASSERT( content != nullptr );
  content->clear();
  if( !isValid() || sealed.size() < c_overhead || sealed.size() > c_maxContentBytes + c_overhead )
    return false;

  const QByteArray nonce_bytes = nonce( entry_index, chunk_index );
  const QByteArray associated = associatedData( entry_header, last_chunk );
  const qsizetype content_size = sealed.size() - c_overhead;
  QByteArray opened( content_size, Qt::Uninitialized );
  const quint8* const data = reinterpret_cast<const quint8*>( sealed.constData() );
  if( !AesGcm::decrypt( reinterpret_cast<const quint8*>( m_key.constData() ), reinterpret_cast<const quint8*>( nonce_bytes.constData() ),
                        reinterpret_cast<const quint8*>( associated.constData() ), static_cast<int>( associated.size() ),
                        data, content_size, data + content_size, reinterpret_cast<quint8*>( opened.data() ) ) )
  {
    if( !opened.isEmpty() )
      OPENSSL_cleanse( opened.data(), static_cast<std::size_t>( opened.size() ) );
    return false;
  }
  *content = opened;
  return true;
}
