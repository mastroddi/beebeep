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


#ifndef MM_LIVECHANNEL_H
#define MM_LIVECHANNEL_H

#include "LiveChannelPath.h"

class LiveChannelFrameReceiver;

#include <QByteArray>
#include <QUuid>

/**
 * @class LiveChannel
 * @brief A live session's sealed frame channel, as a plugin sees it: send frames on a stream, know each participant's path.
 *
 * Handed out by PluginHostInterface::liveChannel() for a mode whose
 * manifest sets needsLiveChannel, once onLiveChannelReady() was called;
 * the frames come back through PluginSessionInterface::onLiveFrameReceived()
 * and a path change through onParticipantPathChanged() (its `channel`).
 * **The plugin never touches key material**: the host mints the keys,
 * carries them in the session's Start and Ack( 0 ), seals and opens.
 * **A pure interface, no QObject**: a plugin library links Qt only, and a
 * signal of a class compiled into BeeBEEP would be a symbol it cannot
 * resolve -- the host calls the session, as for everything else.
 *
 * Sequenced mode only, for now: a frame is sent once, a lost one is
 * not repeated, a late one is dropped; the plugin sees the sequence
 * numbers and repairs (a jitter buffer, concealment). Streams 0-254
 * are the plugin's.
 *
 * **Threads**: the channel's socket, keys and windows live on a thread of
 * their own, so no frame waits behind Core's event loop. **send(),
 * sendTo(), pathTo(), maxPayloadBytes() and setFrameReceiver() may be
 * called from any thread**, from onLiveChannelReady() until
 * onLiveChannelClosed(); after the close send() returns false and pathTo()
 * None. **The object stays valid until the session object is destroyed**,
 * so a plugin thread finishing a send() while the close is told is safe; a
 * plugin stops its own threads' use of the channel before its session
 * object goes. Received frames come through onLiveFrameReceived() on Core's
 * thread, or -- once a LiveChannelFrameReceiver is set -- to it on the
 * channel's thread (its own contract says what it may do there).
 */
class LiveChannel
{
public:
  virtual ~LiveChannel() = default;

  /** @brief The largest payload one frame carries: larger ones are refused (a frame is one datagram, never fragmented). */
  [[nodiscard]] virtual int maxPayloadBytes() const = 0;

  /**
   * @brief Sends one frame on stream_id to every participant the channel reaches, on each one's path; sealed once per recipient, under that pair's key.
   * @return False when the frame was refused (too large, the stream reserved, the channel closed) or no participant has a path now; true means
   *         accepted for at least one participant with a path -- the datagram itself is written on the channel's thread, and a frame the path
   *         turns out not to carry there is counted liveChannelNotSent.
   */
  virtual bool send( quint8 stream_id, const QByteArray& bytes ) = 0;

  /** @brief send() to one participant. */
  virtual bool sendTo( const QUuid& participant, quint8 stream_id, const QByteArray& bytes ) = 0;

  /** @brief Where frames to participant go now; LiveChannelPath::None outside the channel. */
  [[nodiscard]] virtual LiveChannelPath pathTo( const QUuid& participant ) const = 0;

  /**
   * @brief Hands every frame on the plugin's streams to receiver, on the channel's own thread, instead of onLiveFrameReceived(); nullptr goes back to it.
   *
   * Returns only when no call into the previous receiver is running and none starts after it. **Refused (false, with a warning) from inside
   * any receiver's onLiveFrame()** -- it would wait for itself; the test is per thread, so a call on another channel from there is refused
   * too -- and for a non-null receiver once the channel is closed. A call from a
   * thread that holds a lock the receiver takes cannot be detected: LiveChannelFrameReceiver's lock order forbids it.
   */
  virtual bool setFrameReceiver( LiveChannelFrameReceiver* receiver ) = 0;
};

#endif // MM_LIVECHANNEL_H
