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

#include "AttachmentThumbnailCache.h"

#include <QMutexLocker>

void AttachmentThumbnailCache::insert( const QString& hash_hex, const QByteArray& bytes )
{
  const QMutexLocker locker( &m_mutex );
  if( !m_bytes.contains( hash_hex ) )
    m_bytes.insert( hash_hex, bytes );
}

bool AttachmentThumbnailCache::contains( const QString& hash_hex ) const
{
  const QMutexLocker locker( &m_mutex );
  return m_bytes.contains( hash_hex );
}

QByteArray AttachmentThumbnailCache::bytes( const QString& hash_hex ) const
{
  const QMutexLocker locker( &m_mutex );
  return m_bytes.value( hash_hex );
}

int AttachmentThumbnailCache::size() const
{
  const QMutexLocker locker( &m_mutex );
  return static_cast<int>( m_bytes.size() );
}
