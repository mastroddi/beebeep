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

#include "ChatWindowIcon.h"
#include "TrayBadgeIcon.h"

#include <QPainter>
#include <QPixmap>

#include <algorithm>

namespace
{
/** @brief The dot's diameter, a share of the icon's side: 7 px at 16. */
constexpr qreal c_dotShare = 0.42;
/** @brief The gap cut around the dot, a share of the side: it keeps its edge on a red picture. */
constexpr qreal c_gapShare = 0.07;
} // anonymous namespace

namespace ChatWindowIcon
{

QImage withDot( QImage avatar )
{
  avatar = avatar.convertToFormat( QImage::Format_ARGB32_Premultiplied );
  const qreal side = std::min( avatar.width(), avatar.height() );
  const qreal diameter = side * c_dotShare;
  const qreal gap = std::max( 1.0, side * c_gapShare );
  const QRectF dot( avatar.width() - diameter, avatar.height() - diameter, diameter, diameter );
  QPainter painter( &avatar );
  painter.setRenderHint( QPainter::Antialiasing );
  painter.setPen( Qt::NoPen );
  painter.setCompositionMode( QPainter::CompositionMode_Clear );
  painter.setBrush( Qt::black );
  painter.drawEllipse( dot.adjusted( -gap, -gap, gap, gap ) );
  painter.setCompositionMode( QPainter::CompositionMode_SourceOver );
  painter.setBrush( TrayBadgeIcon::c_diskColor );
  painter.drawEllipse( dot );
  return avatar;
}

QIcon make( const std::function<QImage( int side )>& avatar_at, bool unread )
{
  QIcon icon;
  for( const int side : c_sides )
  {
    const QImage avatar = avatar_at( side );
    if( !avatar.isNull() )
      icon.addPixmap( QPixmap::fromImage( unread ? withDot( avatar ) : avatar ) );
  }
  return icon;
}

} // namespace ChatWindowIcon
