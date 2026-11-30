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

#include "ChatArchiveImageProvider.h"
#include "ChatArchiveImageCache.h"

ChatArchiveImageProvider::ChatArchiveImageProvider( const ChatArchiveImageCache& cache )
 : QQuickImageProvider( QQuickImageProvider::Image ),
   m_cache( cache )
{
}

QImage ChatArchiveImageProvider::requestImage( const QString& id, QSize* size, const QSize& requested_size )
{
  QImage image = m_cache.image( id.section( QLatin1Char( '?' ), 0, 0 ) );
  if( !image.isNull() && requested_size.height() > 0 && requested_size.height() < image.height() )
    image = image.scaledToHeight( requested_size.height(), Qt::SmoothTransformation );
  if( size )
    *size = image.size();
  return image;
}
