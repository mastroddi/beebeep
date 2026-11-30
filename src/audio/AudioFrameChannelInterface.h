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

#ifndef MM_AUDIOFRAMECHANNELINTERFACE_H
#define MM_AUDIOFRAMECHANNELINTERFACE_H

#include <QByteArray>

#include <functional>

/**
 * @class AudioFrameChannelInterface
 * @brief Where a pipeline sends its encoded frames, and where the far end's arrive from.
 *
 * The channel numbers each frame it sends (a per-channel sequence, a gap in
 * it a lost frame) and stamps it with its own sender clock in milliseconds;
 * the receiver gets both with the bytes. A plugin's live channel does that
 * already; an in-memory channel in a test does it itself.
 *
 * **Deliberately no transport named here**: a call sends over a UDP live
 * channel today, a walkie-talkie over Bluetooth later -- the pipeline only
 * ever sees this interface.
 */
class AudioFrameChannelInterface
{
public:
  /** @brief Receives one frame of the far end: its sequence, the sender's clock at send, the bytes. */
  using FrameReceiver = std::function<void( quint32 sequence, qint64 sender_msecs, const QByteArray& frame )>;

  virtual ~AudioFrameChannelInterface() = default;

  /** @brief Sends one encoded frame, without waiting; a frame the channel cannot carry is dropped, never queued for later. */
  virtual void sendFrame( const QByteArray& frame ) = 0;

  /** @brief Sets who receives the far end's frames; an empty receiver drops them. */
  virtual void setFrameReceiver( FrameReceiver receiver ) = 0;
};

#endif // MM_AUDIOFRAMECHANNELINTERFACE_H
