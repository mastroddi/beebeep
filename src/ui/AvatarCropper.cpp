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


#include "AvatarCropper.h"
#include "AvatarImagePreparer.h"
#include "LocalPictureImageProvider.h"
#include "Log.h"
#include "LogText.h"
#include "SafePictureReader.h"

#include <QImageIOHandler>
#include <QImageReader>

#include <algorithm>

AvatarCropper::AvatarCropper( QObject* parent )
 : QObject( parent )
{
  setObjectName( QStringLiteral( "AvatarCropper" ) );
}

bool AvatarCropper::begin( const QUrl& file_url )
{
  const QString path = file_url.isLocalFile() ? file_url.toLocalFile() : file_url.toString();
  QImageReader reader( path );
  SafePictureReader::prepare( reader );
  reader.setAutoTransform( true );
  QSize size = reader.size();
  if( size.isValid() && ( reader.transformation() & QImageIOHandler::TransformationRotate90 ) )
    size.transpose(); // drawn upright, as the screen's Image draws it
  if( !size.isValid() )
    size = reader.read().size(); // a format that says its size only once read
  if( size.isEmpty() )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "cannot read" << qPrintable( LogText::path( path ) ) << "as a picture:" << reader.errorString();
    end();
    return false;
  }
  m_path = path;
  m_imageSize = size;
  setFrame( AvatarCropFrame( QSizeF( size ), m_frameSide ) );
  return true;
}

QUrl AvatarCropper::pictureSource() const
{
  return m_path.isEmpty() ? QUrl() : LocalPictureImageProvider::url( m_path );
}

void AvatarCropper::end()
{
  m_path.clear();
  m_imageSize = QSize();
  setFrame( AvatarCropFrame() );
}

void AvatarCropper::setFrameSide( qreal frame_side )
{
  if( qFuzzyCompare( m_frameSide, frame_side ) )
    return;
  m_frameSide = frame_side;
  AvatarCropFrame frame = m_frame;
  if( frame.isValid() )
    frame.setFrameSide( frame_side );
  else if( !m_imageSize.isEmpty() )
    frame = AvatarCropFrame( QSizeF( m_imageSize ), frame_side );
  setFrame( frame );
}

bool AvatarCropper::canZoomIn() const noexcept
{
  return m_frame.isValid() && m_frame.scale() < m_frame.maximumScale();
}

bool AvatarCropper::canZoomOut() const noexcept
{
  return m_frame.isValid() && m_frame.scale() > m_frame.minimumScale();
}

void AvatarCropper::panBy( qreal dx, qreal dy )
{
  AvatarCropFrame frame = m_frame;
  frame.panBy( QPointF( dx, dy ) );
  setFrame( frame );
}

void AvatarCropper::zoomBy( qreal factor, qreal anchor_x, qreal anchor_y )
{
  AvatarCropFrame frame = m_frame;
  frame.zoomBy( factor, QPointF( anchor_x, anchor_y ) );
  setFrame( frame );
}

void AvatarCropper::zoomIn()
{
  zoomBy( c_zoomStep );
}

void AvatarCropper::zoomOut()
{
  zoomBy( 1 / c_zoomStep );
}

QByteArray AvatarCropper::crop()
{
  if( !m_frame.isValid() )
    return QByteArray();
  QImageReader reader( m_path );
  SafePictureReader::prepare( reader );
  reader.setAutoTransform( true );
  const QImage image = reader.read();
  if( image.isNull() )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "cannot read" << qPrintable( LogText::path( m_path ) ) << "to crop it:" << reader.errorString();
    return QByteArray();
  }
  // The frame's square in whole pixels, inside the picture and square still.
  QRect square = m_frame.sourceRect().toRect().intersected( image.rect() );
  const int side = std::min( square.width(), square.height() );
  square.setSize( QSize( side, side ) );
  const QByteArray png_bytes = AvatarImagePreparer::pngFromImage( image.copy( square ) );
  if( png_bytes.isEmpty() )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "cannot make the cropped avatar";
    return QByteArray();
  }
  qCDebug( lcUi ) << qPrintable( objectName() ) << "cropped" << square << "of a" << image.size() << "picture";
  return png_bytes;
}

void AvatarCropper::setFrame( const AvatarCropFrame& frame )
{
  m_frame = frame;
  emit changed();
}
