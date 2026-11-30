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

#ifndef MM_LIVECHANNELRECEIVERSLOT_H
#define MM_LIVECHANNELRECEIVERSLOT_H

#include <QByteArray>
#include <QMutex>
#include <QUuid>

class LiveChannelFrameReceiver;

/**
 * @class LiveChannelReceiverSlot
 * @brief The plugin's LiveChannelFrameReceiver of one channel and the lock that makes swapping it safe while frames are being handed over.
 *
 * The channel's worker calls deliver() for every frame on its own thread;
 * the plugin calls set() from any thread. **set() returns only when no call
 * into the previous receiver is running, and none starts after it**: the
 * one mutex is held around each onLiveFrame() and around the swap -- on the
 * hot path only the worker takes it, uncontended. **A set() from inside
 * onLiveFrame() is refused in every build** (it would wait for itself): a
 * thread_local flag marks the callback, set() returns false and warns.
 * **Deliberately per thread, not per channel**: a receiver of one channel
 * setting another channel's receiver is refused too, though it could not
 * deadlock -- the conservative answer, and one no plugin needs.
 * After close() no receiver is ever called again.
 */
class LiveChannelReceiverSlot
{
public:
  /** @brief Makes receiver the one deliver() calls (nullptr: none); false, with a warning, when called from inside onLiveFrame() or after close() with a receiver. */
  bool set( LiveChannelFrameReceiver* receiver );

  /** @brief Hands one frame to the receiver; false when there is none (the caller then takes the default path). */
  bool deliver( const QUuid& from, quint8 stream_id, quint32 sequence, quint32 timestamp_msecs, const QByteArray& bytes, qint64 received_at_nsecs );

  /** @brief No receiver is called after this returns; a delivery in progress has ended. */
  void close();

private:
  QMutex m_mutex;
  LiveChannelFrameReceiver* mp_receiver{ nullptr };
  bool m_closed{ false };
};

#endif // MM_LIVECHANNELRECEIVERSLOT_H
