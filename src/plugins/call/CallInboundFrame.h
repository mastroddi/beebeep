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

#ifndef MM_CALLINBOUNDFRAME_H
#define MM_CALLINBOUNDFRAME_H

#include <QByteArray>
#include <QUuid>

/**
 * @struct CallInboundFrame
 * @brief One frame of the far end as the live channel handed it over, waiting in CallFrameRing for the media thread.
 */
struct CallInboundFrame
{
  QUuid from;                  /**< The sender: a group call's engine keeps one jitter buffer per sender. */
  quint32 sequence{ 0 };
  quint32 timestampMsecs{ 0 }; /**< The sender's clock, as the channel stamped it. */
  qint64 receivedAtNsecs{ 0 }; /**< When the socket read it (LiveChannelFrameReceiver::nowNsecs()'s clock): the arrival the jitter buffer counts. */
  QByteArray bytes;
};

#endif // MM_CALLINBOUNDFRAME_H
