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


#ifndef MM_SCREENSHAREVIEWER_H
#define MM_SCREENSHAREVIEWER_H

#include <QList>
#include <QPoint>
#include <QUuid>

#include <utility>

/**
 * @struct ScreenShareViewer
 * @brief One viewer as the sharer keeps it: its state, its window of frames in flight, its timers.
 *
 * **Every viewer has a stream of its own** -- its own frame sequence, its
 * own byte count, its own keyframe -- because what it holds is its own: a
 * viewer paced down by a slow link gets the newest screen when it is ready
 * again, never the changes it missed (the 5.x's bug). A plain data holder
 * with the two counts the window needs; ScreenShareSession decides.
 */
struct ScreenShareViewer
{
  /** @brief Where the viewer is. Local, never on the wire. */
  enum class State
  {
    Invited,  /**< Offered, no Ready yet. */
    Watching, /**< Ready came: frames flow. */
    Left      /**< Gone: stopped, timed out, or let go by the ack timeout. */
  };

  QUuid userId;
  State state{ State::Invited };
  qint64 invitedAtMsecs{ 0 };        ///< The Offer, on the session's clock.
  quint32 offerSequence{ 0 };        ///< The host's sequence of the Offer (Bounded): its delivery failure lets the viewer go.
  qint64 lastSentAtMsecs{ 0 };       ///< The last part sent to it: a keep-alive is due keepAliveSecs later.
  qint64 lastProgressAtMsecs{ 0 };   ///< The last ack, or when it started watching or got its ack-timeout keyframe: what the ack timeout counts from.
  bool direct{ true };               ///< Reached on a direct link now: frames go only then (the mode needs one); on a relay or none it hears nothing until the path comes back or its silence ends it.
  quint32 codecs{ 0 };               ///< Its Ready's codec mask.
  quint32 cacheBytes{ 0 };           ///< Its Ready's cache size.
  bool keyframeDue{ true };          ///< The next frame to it is a keyframe: its first, after its request, after a size change.
  bool ackTimeoutKeyframeSent{ false }; ///< The ack timeout already gave it a keyframe: the next expiry lets it go.
  quint32 lastFrameSeq{ 0 };         ///< The last frame sent to it (its sequence starts at 1).
  quint32 lastAckedFrameSeq{ 0 };
  quint64 bytesSent{ 0 };            ///< Frame bytes sent to it since it started watching.
  quint64 bytesAcked{ 0 };           ///< Its last ack's byte offset.
  QList<std::pair<quint32, quint64>> inFlight; ///< Frames sent and not acked: the sequence and the byte count once it was sent.
  QPoint lastCursor{ -1, -1 };      ///< The pointer's position in the last frame sent to it: a keep-alive carries it on, a move alone is a keep-alive.

  [[nodiscard]] int framesInFlight() const noexcept { return static_cast<int>( inFlight.size() ); }
  [[nodiscard]] quint64 bytesInFlight() const noexcept { return bytesSent > bytesAcked ? bytesSent - bytesAcked : 0; }
};

#endif // MM_SCREENSHAREVIEWER_H
