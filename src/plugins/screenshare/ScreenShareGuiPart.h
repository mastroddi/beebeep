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

#ifndef MM_SCREENSHAREGUIPART_H
#define MM_SCREENSHAREGUIPART_H

#include "ScreenShareCaptureFrames.h"

#include <QImage>
#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QVariant>
#include <QVideoSink>

#include <functional>
#include <memory>

class PluginGuiLink;

/**
 * @class ScreenShareGuiPart
 * @brief A screen share's GUI side (PluginInterface::createGuiPart()): the sharer's capture, the viewer's picture, on the GUI thread.
 *
 * Made by BeeBEEP on the GUI thread when the share starts here, whether a
 * window is open or not, and deleted at its end. **It speaks first**
 * (ScreenShareGuiMessage): ready when it is made; the session asks for the
 * capture only then, and gets the frames the capture fills by a
 * ScreenShareCaptureHandle -- the one object both sides share. A part made
 * late (an interface busy, a session locked) loses nothing: the sharer
 * waits for it within the Offer's timeout.
 *
 * **Deleted while it captures** -- the interface gone before the share --
 * it leaves a failure in the frames: the share ends at the encoder's next
 * frame, its viewers told why.
 *
 * **The viewer's window binds to it as `session`**: the share's state
 * through mirror (the session's mirrored values: state, sharerName,
 * width, paused...; stop() by mirror.invoke( "stop" )), the picture here.
 * The session decodes on Core's side and sends the newest picture, one at a
 * time: each is handed to the window's video sink, the part keeps no
 * reference of its own once it did, and answers shown. Before a sink is set
 * (no window open) it holds the newest one for it; a sink set later with
 * none held asks the session for the newest again.
 */
class ScreenShareGuiPart : public QObject
{
  Q_OBJECT
  Q_PROPERTY( QObject* mirror READ mirror CONSTANT )
  Q_PROPERTY( QVideoSink* videoSink READ videoSink WRITE setVideoSink NOTIFY videoSinkChanged )
  Q_PROPERTY( int pictureWidth READ pictureWidth NOTIFY pictureChanged )
  Q_PROPERTY( int pictureHeight READ pictureHeight NOTIFY pictureChanged )
  Q_PROPERTY( QPoint cursor READ cursorPosition NOTIFY pictureChanged )
public:
  /** @brief Starts a capture filling frames at frames_per_second, on this thread: its owner, deleted to stop it; nullptr (the frames' failure set, error too) when the screen cannot be captured. */
  using CaptureStarter = std::function<std::unique_ptr<QObject>( int frames_per_second, const std::shared_ptr<ScreenShareCaptureFrames>& frames, QString* error )>;

  explicit ScreenShareGuiPart( PluginGuiLink* link, QObject* parent = nullptr );
  ~ScreenShareGuiPart() override;

  /** @brief The test seam: how the capture starts (before the session asks); by default qtCapture(). */
  void setCaptureStarter( CaptureStarter starter );
  /** @brief The real screen (ScreenShareQtCapture) on a desktop build; none on a viewer-only build. */
  [[nodiscard]] static std::unique_ptr<QObject> qtCapture( int frames_per_second, const std::shared_ptr<ScreenShareCaptureFrames>& frames, QString* error );
  [[nodiscard]] bool isCapturing() const noexcept { return mp_capture != nullptr; }

  /** @brief The session's mirrored state (PluginGuiLink::state()). */
  [[nodiscard]] QObject* mirror() const;
  /** @brief Where the window shows the picture (a QML VideoOutput's videoSink): each new picture is handed to it. */
  [[nodiscard]] QVideoSink* videoSink() const { return mp_videoSink.data(); }
  void setVideoSink( QVideoSink* sink );
  [[nodiscard]] int pictureWidth() const noexcept { return m_pictureSize.width(); }
  [[nodiscard]] int pictureHeight() const noexcept { return m_pictureSize.height(); }
  [[nodiscard]] QPoint cursorPosition() const noexcept { return m_cursor; }
  /** @brief Pictures taken from the session. */
  [[nodiscard]] quint64 picturesShown() const noexcept { return m_picturesShown; }
  /** @brief A picture held for a sink not set yet: what a window opened later shows first. */
  [[nodiscard]] bool holdsPicture() const noexcept { return !m_heldPicture.isNull(); }

signals:
  void videoSinkChanged();
  void pictureChanged();

private:
  void onSessionMessage( const QVariant& message );
  void startCapture( int frames_per_second );
  void stopCapture();
  /** @brief The viewer's newest picture: to the sink (no reference kept) or held for one; then shown. */
  void showPicture( const QImage& picture, const QPoint& cursor );

  PluginGuiLink* mp_link;
  CaptureStarter m_captureStarter;
  std::shared_ptr<ScreenShareCaptureFrames> mp_frames;
  std::unique_ptr<QObject> mp_capture;
  QPointer<QVideoSink> mp_videoSink;
  QImage m_heldPicture; ///< Only while no sink is set: handed and dropped when one comes.
  QSize m_pictureSize;
  QPoint m_cursor{ -1, -1 };
  quint64 m_picturesShown = 0;
};

#endif // MM_SCREENSHAREGUIPART_H
