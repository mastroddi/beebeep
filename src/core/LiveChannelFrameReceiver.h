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

#ifndef MM_LIVECHANNELFRAMERECEIVER_H
#define MM_LIVECHANNELFRAMERECEIVER_H

#include <QByteArray>
#include <QUuid>

#include <chrono>

/**
 * @class LiveChannelFrameReceiver
 * @brief Where a plugin takes a live session's frames **on the live channel's own thread**, the moment each one opened and passed its window.
 *
 * Set with LiveChannel::setFrameReceiver(). Without a receiver the frames
 * come through PluginSessionInterface::onLiveFrameReceived() on Core's
 * thread, which is the simple default; a plugin with a media thread of
 * its own (a call) sets one, so that no frame waits behind Core's event
 * loop -- the interface, a chat burst, a database save.
 *
 * **What a receiver may do in onLiveFrame()**: hand the frame on (a ring to
 * its own thread, a copy into its own structure) and call
 * LiveChannel::send(). **It must never block on anything Core's thread can
 * hold**, never call into the host, and never call
 * LiveChannel::setFrameReceiver() from inside the callback (refused: it
 * returns false). **The lock order**: the channel holds its receiver lock
 * around every onLiveFrame(); the receiver may take its own locks under
 * it, but never one that a thread calling setFrameReceiver() -- or Core's
 * thread, which closes the channel -- holds while making that call: the two
 * would wait for each other for ever. **Deliberately no timeout**: closing
 * the channel waits for a callback in progress, so a receiver that never
 * returns hangs the close -- better a visible hang than a callback still
 * running into a session being torn down.
 *
 * **A pure interface, no QObject**, for LiveChannel's own reason.
 */
class LiveChannelFrameReceiver
{
public:
  virtual ~LiveChannelFrameReceiver() = default;

  /**
   * @brief One frame from participant from on one of the plugin's streams, opened and fresh (new or out of order), by either path.
   * @param from The participant's uuid.
   * @param stream_id The plugin's own stream number.
   * @param sequence The sender's per-stream sequence; gaps and repeats are possible.
   * @param timestamp_msecs The sender's media clock, modulo 2^32.
   * @param bytes The decrypted payload.
   * @param received_at_nsecs When the datagram was read from the socket, or for a frame on the TCP fallback when Core handed it over,
   *        on nowNsecs()'s clock: an arrival time for a plugin that queues the frame.
   */
  virtual void onLiveFrame( const QUuid& from, quint8 stream_id, quint32 sequence, quint32 timestamp_msecs, const QByteArray& bytes,
                            qint64 received_at_nsecs ) = 0;

  /** @brief The clock received_at_nsecs is on: std::chrono::steady_clock, in nanoseconds. */
  [[nodiscard]] static qint64 nowNsecs() noexcept
  {
    return std::chrono::duration_cast<std::chrono::nanoseconds>( std::chrono::steady_clock::now().time_since_epoch() ).count();
  }
};

#endif // MM_LIVECHANNELFRAMERECEIVER_H
