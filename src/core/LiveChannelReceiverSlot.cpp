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

#include "LiveChannelReceiverSlot.h"
#include "LiveChannelFrameReceiver.h"
#include "Log.h"

namespace
{
/** True on the thread that is inside a receiver's onLiveFrame() right now. */
thread_local bool t_insideReceiver = false;
} // anonymous namespace

bool LiveChannelReceiverSlot::set( LiveChannelFrameReceiver* receiver )
{
  if( t_insideReceiver )
  {
    qCWarning( lcPlugins ) << "LiveChannelReceiverSlot refuses a new frame receiver from inside onLiveFrame(): it would wait for itself";
    return false;
  }
  QMutexLocker locker( &m_mutex );
  if( m_closed && receiver != nullptr )
  {
    qCWarning( lcPlugins ) << "LiveChannelReceiverSlot refuses a frame receiver on a closed channel";
    return false;
  }
  mp_receiver = receiver;
  return true;
}

bool LiveChannelReceiverSlot::deliver( const QUuid& from, quint8 stream_id, quint32 sequence, quint32 timestamp_msecs, const QByteArray& bytes,
                                       qint64 received_at_nsecs )
{
  QMutexLocker locker( &m_mutex );
  if( m_closed )
    return true; // nothing after the close, and nothing to Core either
  if( mp_receiver == nullptr )
    return false;
  t_insideReceiver = true;
  mp_receiver->onLiveFrame( from, stream_id, sequence, timestamp_msecs, bytes, received_at_nsecs );
  t_insideReceiver = false;
  return true;
}

void LiveChannelReceiverSlot::close()
{
  QMutexLocker locker( &m_mutex );
  m_closed = true;
  mp_receiver = nullptr;
}
