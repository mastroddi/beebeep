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

#include "BackupInfoPayload.h"

#include <QDataStream>
#include <QIODevice>

namespace
{

/** The version this build writes: 1, the creation time and the writer's version. */
constexpr quint8 c_formatVersion = 1;

/** The longest application version read: a bound on untrusted bytes. */
constexpr int c_maxVersionChars = 64;

} // anonymous namespace

BackupInfoPayload::BackupInfoPayload( qint64 created_utc_seconds, const QString& application_version )
  : m_createdUtcSeconds( created_utc_seconds ), m_applicationVersion( application_version.left( c_maxVersionChars ) )
{
}

QByteArray BackupInfoPayload::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream << c_formatVersion << m_createdUtcSeconds << m_applicationVersion;
  return bytes;
}

BackupInfoPayload BackupInfoPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  stream >> version;
  BackupInfoPayload payload;
  if( version >= 1 )
    stream >> payload.m_createdUtcSeconds >> payload.m_applicationVersion;
  if( stream.status() != QDataStream::Ok || payload.m_applicationVersion.size() > c_maxVersionChars )
    return BackupInfoPayload();

  if( ok != nullptr )
    *ok = true;
  return payload;
}
