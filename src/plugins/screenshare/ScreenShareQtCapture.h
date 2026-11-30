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

#ifndef MM_SCREENSHAREQTCAPTURE_H
#define MM_SCREENSHAREQTCAPTURE_H

#include "ScreenShareCaptureFrames.h"

#include <QObject>
#include <QPointer>

#include <memory>

class QScreenCapture;

/**
 * @class ScreenShareQtCapture
 * @brief The sharer's real screen, on the GUI thread: QScreenCapture into a QVideoSink, every frame and the pointer into the shared frames.
 *
 * **On the GUI thread, owned by the share's GUI part**: QGuiApplication's
 * screens, QCursor and Qt Multimedia's capture are the GUI thread's. The
 * encoder, on Core's side, reads only ScreenShareCaptureFrames
 * (ScreenShareQtCaptureSource): nothing here is touched from another
 * thread but the sink's own delivery, which writes the frames under their
 * mutex.
 *
 * **Which screen**: the one the pointer is on when the share starts -- the
 * screen the user is working on -- else the primary; on Wayland the
 * desktop portal asks the user and the API cannot choose. **No pointer
 * shape**: Qt gives none of the system's, so the viewer draws its own
 * arrow at the position. Checked on X11 and Windows that the frames hold
 * no pointer.
 *
 * **Not bounded while the person chooses**: start() returns once the
 * capture is asked for; on Wayland the portal's picker answers later, and
 * until it does no frame comes -- the share stays open on its keep-alives,
 * for as long as the person takes, as before the capture moved here.
 *
 * **Deliberately no pointer position on macOS**: there Qt captures through
 * ScreenCaptureKit with the system's own pointer drawn into every frame,
 * in its real shape -- an arrow of the viewer's own would be a second one.
 *
 * **Refused, not failed**: on macOS a capture BeeBEEP may not make (the
 * Screen Recording permission not granted) fails at once with Qt's
 * generic "unable to find selected QScreen"; the capture then asks the
 * system whether the permission is the reason, so the viewer is told the
 * sharer's computer does not allow it rather than that it broke.
 *
 * **Deliberately no pointer on Wayland**: a Wayland client hears of the
 * pointer only while it is over one of its own windows, in that window's
 * coordinates, and never learns where its windows are -- QCursor::pos()
 * there is the position inside BeeBEEP's window taken as the screen's,
 * frozen once the pointer leaves it, an arrow the viewer would draw in
 * the wrong place. Qt's portal request asks for the pointer hidden and
 * reads none of its metadata, so the frames hold none either; the
 * position as the compositor knows it needs a capture of our own through
 * the portal.
 *
 * **Only a real end is told**: the capture's error (a refusal among them)
 * leaves a failure in the frames, which ends the share at the encoder's
 * next frame. **Deliberately not frames that stop coming** -- a
 * screensaver, a locked session, a GUI that stalls: the share stays up on
 * its keep-alives, the viewers keep the last picture with no notice, and
 * the next frame goes on from it. Deleted, it stops; whether that is a
 * failure is its owner's to say (ScreenShareGuiPart: the part gone before
 * the share is one).
 */
class ScreenShareQtCapture : public QObject
{
  Q_OBJECT
public:
  ScreenShareQtCapture( int max_frames_per_second, std::shared_ptr<ScreenShareCaptureFrames> frames, QObject* parent = nullptr );
  /** @brief Stops the capture: no failure of its own. */
  ~ScreenShareQtCapture() override;

  /** @brief Starts capturing into the frames (their title set first); false (and why) when the screen cannot be captured, the frames saying whether it was refused. */
  bool start( QString* error );
  /** @brief Whether the pointer's position is read on this windowing system (Qt's platform name): not on Wayland, not on macOS (the frames carry it). */
  [[nodiscard]] static bool readsThePointer( QStringView platform_name ) noexcept;

private:
  int m_maxFramesPerSecond;
  std::shared_ptr<ScreenShareCaptureFrames> mp_frames;
  QPointer<QScreenCapture> mp_capture;
};

#endif // MM_SCREENSHAREQTCAPTURE_H
