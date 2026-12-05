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



#ifndef MM_AVATARCROPPER_H
#define MM_AVATARCROPPER_H

#include "AvatarCropFrame.h"

#include <QObject>
#include <QSize>
#include <QString>
#include <QUrl>

/**
 * @brief The avatar's crop screen as QML sees it (context property `avatarCropper`): one picture under a round frame, moved and zoomed, and the square the frame holds written as the avatar's file.
 *
 * The QML draws the picture where imageX/imageY/imageWidth/imageHeight
 * say and turns the person's gestures into panBy() and zoomBy(); the rules
 * -- the picture always covers the circle, how far a zoom goes -- are
 * AvatarCropFrame's. crop() reads the picture upright, cuts the square and
 * returns it as PNG bytes at most PngImage::c_maxAvatarDimension across,
 * the size Core keeps -- **in memory, never a file**: the person's photo
 * goes straight to their profile.
 *
 * **Deliberately the picture's size first, its pixels at crop() only**: a
 * computer's file may be a 50-megapixel photo; the screen draws it scaled,
 * and only the one cut decodes it whole.
 */
class AvatarCropper : public QObject
{
  Q_OBJECT
  Q_PROPERTY( bool ready READ isReady NOTIFY changed )
  Q_PROPERTY( qreal frameSide READ frameSide WRITE setFrameSide NOTIFY changed )
  Q_PROPERTY( qreal imageX READ imageX NOTIFY changed )
  Q_PROPERTY( qreal imageY READ imageY NOTIFY changed )
  Q_PROPERTY( qreal imageWidth READ imageWidth NOTIFY changed )
  Q_PROPERTY( qreal imageHeight READ imageHeight NOTIFY changed )
  Q_PROPERTY( bool canZoomIn READ canZoomIn NOTIFY changed )
  Q_PROPERTY( bool canZoomOut READ canZoomOut NOTIFY changed )
  Q_PROPERTY( QUrl pictureSource READ pictureSource NOTIFY changed )

public:
  /** @brief One step of zoomIn()/zoomOut(): the + and - keys, a screen reader's increase and decrease. */
  static constexpr qreal c_zoomStep = 1.25;

  /** @param parent Owner; null for a parentless object. */
  explicit AvatarCropper( QObject* parent = nullptr );

  /** @brief Takes the picture at file_url, zoomed out and centred under the frame; false when it cannot be read as a picture. */
  Q_INVOKABLE bool begin( const QUrl& file_url );
  /** @brief Forgets the picture: the screen closed. */
  Q_INVOKABLE void end();
  /** @brief A picture taken and a frame with a size. */
  [[nodiscard]] bool isReady() const noexcept { return m_frame.isValid(); }
  /** @brief The picture taken, as the crop screen's Image draws it (through SafePictureReader, never a file: URL); empty before begin(). */
  [[nodiscard]] QUrl pictureSource() const;

  [[nodiscard]] qreal frameSide() const noexcept { return m_frameSide; }
  /** @brief The circle's diameter in view pixels, as the screen lays it out. */
  void setFrameSide( qreal frame_side );

  /** @brief Where the picture's top-left is drawn, in view pixels from the frame's top-left. */
  [[nodiscard]] qreal imageX() const noexcept { return m_frame.imageTopLeft().x(); }
  [[nodiscard]] qreal imageY() const noexcept { return m_frame.imageTopLeft().y(); }
  /** @brief The picture's drawn size, in view pixels. */
  [[nodiscard]] qreal imageWidth() const noexcept { return m_frame.imageSize().width() * m_frame.scale(); }
  [[nodiscard]] qreal imageHeight() const noexcept { return m_frame.imageSize().height() * m_frame.scale(); }
  [[nodiscard]] bool canZoomIn() const noexcept;
  [[nodiscard]] bool canZoomOut() const noexcept;

  /** @brief The picture dragged by dx, dy view pixels. */
  Q_INVOKABLE void panBy( qreal dx, qreal dy );
  /** @brief The zoom multiplied by factor around anchor_x, anchor_y, in view pixels from the circle's middle. */
  Q_INVOKABLE void zoomBy( qreal factor, qreal anchor_x = 0, qreal anchor_y = 0 );
  Q_INVOKABLE void zoomIn();
  Q_INVOKABLE void zoomOut();

  /** @brief The square the frame holds, as PNG bytes; empty when it could not be made. */
  Q_INVOKABLE QByteArray crop();

  /** @brief The geometry, for the tests. */
  [[nodiscard]] const AvatarCropFrame& frame() const noexcept { return m_frame; }

signals:
  void changed();

private:
  void setFrame( const AvatarCropFrame& frame );

  QString m_path;
  QSize m_imageSize;
  qreal m_frameSide = 0;
  AvatarCropFrame m_frame;
};

#endif // MM_AVATARCROPPER_H
