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

#include "ChatArchiveImageCache.h"

#include <QMutexLocker>

void ChatArchiveImageCache::retain( const QString& hash_hex, const QImage& image )
{
  const QMutexLocker locker( &m_mutex );
  if( !m_images.contains( hash_hex ) )
    m_images.insert( hash_hex, image );
  ++m_holders[ hash_hex ];
}

void ChatArchiveImageCache::release( const QString& hash_hex )
{
  const QMutexLocker locker( &m_mutex );
  const auto holders = m_holders.find( hash_hex );
  if( holders == m_holders.end() )
    return;
  if( --holders.value() <= 0 )
  {
    m_holders.erase( holders );
    m_images.remove( hash_hex );
  }
}

QImage ChatArchiveImageCache::image( const QString& hash_hex ) const
{
  const QMutexLocker locker( &m_mutex );
  return m_images.value( hash_hex );
}

int ChatArchiveImageCache::size() const
{
  const QMutexLocker locker( &m_mutex );
  return static_cast<int>( m_images.size() );
}
