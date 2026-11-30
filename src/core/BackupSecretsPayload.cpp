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

#include "BackupSecretsPayload.h"
#include "SecretBytes.h"

#include <QDataStream>
#include <QIODevice>
#include <QtEndian>

#include <cstring>
#include <utility>

namespace
{

constexpr quint8 c_formatVersion = 1;

/** Sets stream to the payload's pinned form. */
void pin( QDataStream& stream )
{
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
}

} // anonymous namespace

BackupSecretsPayload::BackupSecretsPayload( const QMap<QString, QByteArray>& secrets )
{
  // Deep copies: the payload's own bytes, so wipe() reaches them and nothing else.
  for( auto it = secrets.cbegin(); it != secrets.cend(); ++it )
    m_secrets.insert( it.key(), QByteArray( it.value().constData(), it.value().size() ) );
}

BackupSecretsPayload::~BackupSecretsPayload()
{
  wipe();
}

BackupSecretsPayload::BackupSecretsPayload( BackupSecretsPayload&& other ) noexcept :
    m_secrets( std::exchange( other.m_secrets, QMap<QString, QByteArray>() ) )
{
}

BackupSecretsPayload& BackupSecretsPayload::operator=( BackupSecretsPayload&& other ) noexcept
{
  if( this != &other )
  {
    wipe();
    m_secrets = std::exchange( other.m_secrets, QMap<QString, QByteArray>() );
  }
  return *this;
}

void BackupSecretsPayload::wipe() noexcept
{
  for( auto it = m_secrets.begin(); it != m_secrets.end(); ++it )
    SecretBytes::wipe( it.value() );
  m_secrets.clear();
}

QByteArray BackupSecretsPayload::toByteArray() const
{
  // **Deliberately sized once and filled in place**: a buffer that grows
  // frees its earlier block, part of the secrets in it, with no cleanse.
  // The bytes QDataStream would write: a QString as quint32 byte count and
  // UTF-16 (0xFFFFFFFF for a null one), a QByteArray as quint32 count and
  // bytes (0xFFFFFFFF for a null one).
  qsizetype size = 1 + 4;
  for( auto it = m_secrets.cbegin(); it != m_secrets.cend(); ++it )
    size += 4 + it.key().size() * 2 + 4 + it.value().size();

  QByteArray bytes( size, Qt::Uninitialized );
  uchar* out = reinterpret_cast<uchar*>( bytes.data() );
  const auto put_count = [ &out ]( quint32 count )
  {
    qToBigEndian( count, out );
    out += 4;
  };
  *out++ = c_formatVersion;
  put_count( quint32( m_secrets.size() ) );
  for( auto it = m_secrets.cbegin(); it != m_secrets.cend(); ++it )
  {
    const QString& key = it.key();
    put_count( key.isNull() ? 0xFFFFFFFF : quint32( key.size() * 2 ) );
    for( const QChar character : key )
    {
      qToBigEndian( character.unicode(), out );
      out += 2;
    }
    const QByteArray& value = it.value();
    put_count( value.isNull() ? 0xFFFFFFFF : quint32( value.size() ) );
    if( !value.isEmpty() )
      std::memcpy( out, value.constData(), size_t( value.size() ) );
    out += value.size();
  }
  Q_ASSERT( out == reinterpret_cast<uchar*>( bytes.data() ) + size );
  return bytes;
}

BackupSecretsPayload BackupSecretsPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  pin( stream );
  quint8 version = 0;
  stream >> version;
  BackupSecretsPayload payload;
  if( version >= 1 )
  {
    quint32 count = 0;
    stream >> count;
    if( stream.status() != QDataStream::Ok || count > c_maxSecrets )
      return BackupSecretsPayload();
    for( quint32 i = 0; i < count; ++i )
    {
      QString key;
      QByteArray value;
      stream >> key >> value;
      const bool good = stream.status() == QDataStream::Ok && !key.isEmpty() && !payload.m_secrets.contains( key ) && value.size() <= c_maxValueBytes;
      if( !good )
      {
        SecretBytes::wipe( value );
        return BackupSecretsPayload(); // payload's destructor wipes what was read
      }
      payload.m_secrets.insert( key, value );
    }
  }
  if( stream.status() != QDataStream::Ok )
    return BackupSecretsPayload();

  if( ok != nullptr )
    *ok = true;
  return payload;
}
