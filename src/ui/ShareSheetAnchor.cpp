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

#include "ShareSheetAnchor.h"

namespace ShareSheetAnchor
{

QRectF inView( const QRectF& anchor_rect, const QSizeF& view_size, bool origin_at_bottom ) noexcept
{
  const QRectF view( QPointF( 0, 0 ), view_size );
  const QRectF visible = anchor_rect.intersected( view );
  if( visible.isEmpty() )
    return QRectF( view.center(), QSizeF( 0, 0 ) );
  if( !origin_at_bottom )
    return visible;
  return QRectF( visible.x(), view_size.height() - visible.bottom(), visible.width(), visible.height() );
}

} // namespace ShareSheetAnchor
