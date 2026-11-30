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

#include "LinkSendQueue.h"

void LinkSendQueue::setMediaBytesPerBulkFrame( qint64 bytes ) noexcept
{
  m_mediaBytesPerBulkFrame = qMax( qint64{ 0 }, bytes );
}

std::size_t LinkSendQueue::indexOf( SmartSendClass::Class send_class ) noexcept
{
  return static_cast<std::size_t>( send_class );
}

void LinkSendQueue::enqueue( Entry entry )
{
  const std::size_t index = indexOf( entry.sendClass );
  m_frames[ index ] += 1;
  m_bytes[ index ] += entry.wireBytes;

  switch( entry.sendClass )
  {
  case SmartSendClass::Class::Control:
    m_control.append( std::move( entry ) );
    break;
  case SmartSendClass::Class::Media:
    m_media.append( std::move( entry ) );
    break;
  case SmartSendClass::Class::Bulk:
  case SmartSendClass::Class::Fence:
  case SmartSendClass::Class::NumClasses:
    m_bulk.append( std::move( entry ) );
    break;
  }
}

std::optional<qint64> LinkSendQueue::replaceWaitingControl( Entry entry )
{
  for( Entry& waiting : m_control )
  {
    if( waiting.type != entry.type )
      continue;
    const qint64 replaced_bytes = waiting.wireBytes;
    m_bytes[ indexOf( SmartSendClass::Class::Control ) ] += entry.wireBytes - replaced_bytes;
    entry.sendClass = SmartSendClass::Class::Control;
    waiting = std::move( entry );
    return replaced_bytes;
  }
  return std::nullopt;
}

LinkSendQueue::Entry LinkSendQueue::takeFrom( QList<Entry>& fifo )
{
  Entry entry = fifo.takeFirst();
  const std::size_t index = indexOf( entry.sendClass );
  m_frames[ index ] -= 1;
  m_bytes[ index ] -= entry.wireBytes;
  return entry;
}

std::optional<LinkSendQueue::Entry> LinkSendQueue::takeNext()
{
  if( !m_control.isEmpty() )
    return takeFrom( m_control );

  const bool is_bulk_waiting = !m_bulk.isEmpty();
  const bool is_fence_first = is_bulk_waiting && m_bulk.first().sendClass == SmartSendClass::Class::Fence;

  if( !m_media.isEmpty() )
  {
    // Bulk's share: a waiting chunk goes once Media has had its bytes --
    // never a fence, which waits for Media to empty.
    if( is_bulk_waiting && !is_fence_first && m_mediaBytesPerBulkFrame > 0 && m_mediaBytesSinceBulk >= m_mediaBytesPerBulkFrame )
    {
      m_mediaBytesSinceBulk = 0;
      return takeFrom( m_bulk );
    }

    Entry entry = takeFrom( m_media );
    if( is_bulk_waiting )
      m_mediaBytesSinceBulk += entry.wireBytes;
    return entry;
  }

  if( is_bulk_waiting )
  {
    m_mediaBytesSinceBulk = 0;
    return takeFrom( m_bulk );
  }

  return std::nullopt;
}

std::optional<LinkSendQueue::Entry> LinkSendQueue::takeNextAheadOfBulk()
{
  if( !m_control.isEmpty() )
    return takeFrom( m_control );
  if( !m_media.isEmpty() )
    return takeFrom( m_media );
  return std::nullopt;
}

bool LinkSendQueue::isEmpty() const noexcept
{
  return m_control.isEmpty() && m_media.isEmpty() && m_bulk.isEmpty();
}

qsizetype LinkSendQueue::queuedFrames( SmartSendClass::Class send_class ) const noexcept
{
  return send_class == SmartSendClass::Class::NumClasses ? 0 : m_frames[ indexOf( send_class ) ];
}

qint64 LinkSendQueue::queuedBytes( SmartSendClass::Class send_class ) const noexcept
{
  return send_class == SmartSendClass::Class::NumClasses ? 0 : m_bytes[ indexOf( send_class ) ];
}

qsizetype LinkSendQueue::clear() noexcept
{
  const qsizetype dropped = m_control.size() + m_media.size() + m_bulk.size();
  m_control.clear();
  m_media.clear();
  m_bulk.clear();
  m_frames = {};
  m_bytes = {};
  m_mediaBytesSinceBulk = 0;
  return dropped;
}
