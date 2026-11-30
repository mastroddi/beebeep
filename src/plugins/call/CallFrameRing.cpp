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

#include "CallFrameRing.h"

#include <algorithm>
#include <bit>

CallFrameRing::CallFrameRing( int capacity )
 : m_slots( std::bit_ceil( static_cast<quint32>( std::max( 2, capacity ) ) ) ),
   m_mask( static_cast<quint32>( m_slots.size() ) - 1 )
{
}

bool CallFrameRing::push( CallInboundFrame frame )
{
#ifndef QT_NO_DEBUG
  std::thread::id producer{};
  const std::thread::id here = std::this_thread::get_id();
  if( !m_producer.compare_exchange_strong( producer, here ) )
    Q_ASSERT_X( producer == here, "CallFrameRing::push", "a second producer thread: the ring is single-producer" );
#endif
  const quint32 head = m_head.load( std::memory_order_relaxed );
  const quint32 tail = m_tail.load( std::memory_order_acquire ); // the consumer has finished with every slot before tail
  if( head - tail >= static_cast<quint32>( m_slots.size() ) )
  {
    m_dropped.fetch_add( 1, std::memory_order_relaxed );
    return false;
  }
  m_slots[ head & m_mask ] = std::move( frame );
  m_head.store( head + 1, std::memory_order_release ); // the slot's contents before the index that publishes it
  return true;
}

bool CallFrameRing::pop( CallInboundFrame& out )
{
  const quint32 tail = m_tail.load( std::memory_order_relaxed );
  const quint32 head = m_head.load( std::memory_order_acquire );
  if( tail == head )
    return false;
  out = std::move( m_slots[ tail & m_mask ] );
  m_slots[ tail & m_mask ].bytes = QByteArray(); // QByteArray's move assignment swaps: the slot holds out's previous bytes, freed here
  m_tail.store( tail + 1, std::memory_order_release );
  return true;
}
