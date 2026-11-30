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


#include "AvatarCropFrame.h"

#include <QtGlobal>

#include <algorithm>

AvatarCropFrame::AvatarCropFrame( const QSizeF& image_size, qreal frame_side ) noexcept
 : m_imageSize( image_size ),
   m_frameSide( frame_side )
{
  if( !isValid() )
    return;
  m_scale = minimumScale();
  m_centre = QPointF( image_size.width() / 2, image_size.height() / 2 );
}

bool AvatarCropFrame::isValid() const noexcept
{
  return m_imageSize.width() > 0 && m_imageSize.height() > 0 && m_frameSide > 0;
}

void AvatarCropFrame::setFrameSide( qreal frame_side ) noexcept
{
  if( frame_side <= 0 || !isValid() )
    return;
  const qreal kept_zoom = zoom();
  m_frameSide = frame_side;
  m_scale = minimumScale() * kept_zoom;
  clampScale();
  clampCentre();
}

qreal AvatarCropFrame::minimumScale() const noexcept
{
  if( !isValid() )
    return 0;
  return m_frameSide / std::min( m_imageSize.width(), m_imageSize.height() );
}

qreal AvatarCropFrame::maximumScale() const noexcept
{
  return minimumScale() * c_maxZoom;
}

qreal AvatarCropFrame::zoom() const noexcept
{
  const qreal minimum = minimumScale();
  return minimum > 0 ? m_scale / minimum : 1;
}

void AvatarCropFrame::panBy( const QPointF& delta ) noexcept
{
  if( !isValid() )
    return;
  m_centre -= delta / m_scale; // the picture follows the finger: what lies under the circle goes the other way
  clampCentre();
}

void AvatarCropFrame::zoomBy( qreal factor, const QPointF& anchor ) noexcept
{
  if( !isValid() || factor <= 0 )
    return;
  const QPointF under_anchor = m_centre + anchor / m_scale;
  m_scale *= factor;
  clampScale();
  m_centre = under_anchor - anchor / m_scale;
  clampCentre();
}

QRectF AvatarCropFrame::sourceRect() const noexcept
{
  if( !isValid() )
    return QRectF();
  const qreal side = m_frameSide / m_scale;
  return QRectF( m_centre.x() - side / 2, m_centre.y() - side / 2, side, side );
}

QPointF AvatarCropFrame::imageTopLeft() const noexcept
{
  if( !isValid() )
    return QPointF();
  return QPointF( m_frameSide / 2, m_frameSide / 2 ) - m_centre * m_scale;
}

void AvatarCropFrame::clampScale() noexcept
{
  m_scale = std::clamp( m_scale, minimumScale(), maximumScale() );
}

void AvatarCropFrame::clampCentre() noexcept
{
  const qreal half = m_frameSide / m_scale / 2;
  m_centre.setX( std::clamp( m_centre.x(), half, std::max( half, m_imageSize.width() - half ) ) );
  m_centre.setY( std::clamp( m_centre.y(), half, std::max( half, m_imageSize.height() - half ) ) );
}
