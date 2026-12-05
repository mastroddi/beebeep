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

#include "AttachmentImageProvider.h"
#include "AttachmentThumbnailCache.h"
#include "SafePictureReader.h"

AttachmentImageProvider::AttachmentImageProvider( const AttachmentThumbnailCache& cache )
 : QQuickImageProvider( QQuickImageProvider::Image ),
   m_cache( cache )
{
}

QImage AttachmentImageProvider::requestImage( const QString& id, QSize* size, const QSize& requested_size )
{
  QImage image = SafePictureReader::fromData( m_cache.bytes( id.section( QLatin1Char( '?' ), 0, 0 ) ) );
  // Only ever smaller: a thumbnail is never blown up past its own pixels.
  // A side asked as 0 follows the other.
  if( !image.isNull() && ( requested_size.width() > 0 || requested_size.height() > 0 ) )
  {
    const QSize bound( requested_size.width() > 0 ? requested_size.width() : image.width(),
                       requested_size.height() > 0 ? requested_size.height() : image.height() );
    if( bound.width() < image.width() || bound.height() < image.height() )
      image = image.scaled( bound, Qt::KeepAspectRatio, Qt::SmoothTransformation );
  }
  if( size )
    *size = image.size();
  return image;
}
