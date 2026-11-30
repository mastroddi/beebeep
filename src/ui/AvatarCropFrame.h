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



#ifndef MM_AVATARCROPFRAME_H
#define MM_AVATARCROPFRAME_H

#include <QPointF>
#include <QRectF>
#include <QSizeF>

/**
 * @class AvatarCropFrame
 * @brief The geometry of an avatar's crop: a picture moved and zoomed under a round frame, and the square of it the frame holds.
 *
 * Two spaces: the picture's own pixels (upright), and the frame's view
 * pixels, the circle being frameSide() across. scale() is view pixels per
 * picture pixel; centre() is the picture's point under the circle's
 * middle; sourceRect() the square the circle holds, in picture pixels.
 *
 * **The picture always covers the circle**, as WhatsApp and Telegram keep
 * it: the scale never goes below minimumScale() (the picture's short side
 * as wide as the circle) and the centre never so near an edge that the
 * square leaves the picture -- every move and zoom is clamped, so no
 * empty corner can be chosen. **Zoom stops at c_maxZoom** times the
 * smallest: a few hundred pixels of a phone's photo, still sharp at an
 * avatar's size. A zoom keeps the point under its anchor (the fingers'
 * middle, the wheel's pointer) where it was.
 */
class AvatarCropFrame
{
public:
  /** @brief How far one may zoom in, from the picture just covering the circle. */
  static constexpr qreal c_maxZoom = 4.0;

  AvatarCropFrame() = default;
  /** @brief A picture of image_size under a circle frame_side across: zoomed out as far as it goes, centred. */
  AvatarCropFrame( const QSizeF& image_size, qreal frame_side ) noexcept;

  /** @brief A picture and a frame with a size: nothing to crop otherwise. */
  [[nodiscard]] bool isValid() const noexcept;
  [[nodiscard]] const QSizeF& imageSize() const noexcept { return m_imageSize; }
  [[nodiscard]] qreal frameSide() const noexcept { return m_frameSide; }
  /** @brief A frame of another size (a window resized, a phone turned): the same zoom, the same centre, clamped again. */
  void setFrameSide( qreal frame_side ) noexcept;

  [[nodiscard]] qreal scale() const noexcept { return m_scale; }
  [[nodiscard]] qreal minimumScale() const noexcept;
  [[nodiscard]] qreal maximumScale() const noexcept;
  /** @brief scale() over minimumScale(): 1 zoomed out, c_maxZoom in. */
  [[nodiscard]] qreal zoom() const noexcept;
  [[nodiscard]] const QPointF& centre() const noexcept { return m_centre; }

  /** @brief The picture dragged by delta view pixels (right and down are positive): it follows the finger, as far as the circle stays covered. */
  void panBy( const QPointF& delta ) noexcept;
  /**
   * @brief The scale multiplied by factor, between the two limits, the picture's point under anchor staying there.
   * @param factor Above 1 zooms in, below 1 out; the result is clamped to the limits.
   * @param anchor In view pixels from the circle's middle.
   */
  void zoomBy( qreal factor, const QPointF& anchor = QPointF() ) noexcept;

  /** @brief The square the circle holds, in picture pixels: always inside the picture. */
  [[nodiscard]] QRectF sourceRect() const noexcept;
  /** @brief Where the picture's top-left corner is drawn, in view pixels from the frame's top-left. */
  [[nodiscard]] QPointF imageTopLeft() const noexcept;

private:
  void clampScale() noexcept;
  void clampCentre() noexcept;

  QSizeF m_imageSize;
  qreal m_frameSide = 0;
  qreal m_scale = 0;
  QPointF m_centre;
};

#endif // MM_AVATARCROPFRAME_H
