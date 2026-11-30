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

#ifndef MM_SCREENSHAREGUIMESSAGE_H
#define MM_SCREENSHAREGUIMESSAGE_H

#include <QImage>
#include <QPoint>
#include <QVariant>

/**
 * @brief What a screen share's session and its GUI part tell each other (PluginGuiLink, PluginHostInterface::sendToGuiPart()).
 *
 * Values only, queued between Core's thread and the GUI thread. **The part
 * speaks first**: it says ready when it is made, and the session asks
 * nothing of it before -- a part made late (an interface busy, a locked
 * session) misses nothing, and an instance with no interface never hears
 * a request.
 *
 * **One picture in flight**: the viewer's session sends the newest decoded
 * picture, and the next only once the part answered shown; meanwhile it
 * keeps only the newest. An interface that stalls holds one picture, and
 * the acks to the sharer -- sent on decoding, on Core's side -- never wait
 * for it.
 */
namespace ScreenShareGuiMessage
{

enum class Kind
{
  Unknown,
  Ready,        ///< The part to the session: made, listening.
  StartCapture, ///< The session to the part: start the capture at framesPerSecond(); answered by a ScreenShareCaptureHandle.
  StopCapture,  ///< The session to the part: the share stops, the capture with it.
  Capture,      ///< The part to the session: a ScreenShareCaptureHandle.
  Picture,      ///< The viewer's session to the part: the newest decoded picture and the pointer on it.
  Shown         ///< The part to the session: the picture taken, the next one may come.
};

[[nodiscard]] QVariant ready();
[[nodiscard]] QVariant startCapture( int frames_per_second );
[[nodiscard]] QVariant stopCapture();
/** @brief picture: implicitly shared, never written again by whoever made it (the decoder hands out its own copy). */
[[nodiscard]] QVariant picture( const QImage& picture, const QPoint& cursor );
[[nodiscard]] QVariant shown();
[[nodiscard]] Kind kindOf( const QVariant& message );
/** @brief A StartCapture's rate; 1 at least. */
[[nodiscard]] int framesPerSecond( const QVariant& message );
/** @brief A Picture's picture; null for any other message. */
[[nodiscard]] QImage pictureOf( const QVariant& message );
/** @brief A Picture's pointer; (-1, -1) off the picture. */
[[nodiscard]] QPoint cursorOf( const QVariant& message );

} // namespace ScreenShareGuiMessage

#endif // MM_SCREENSHAREGUIMESSAGE_H
