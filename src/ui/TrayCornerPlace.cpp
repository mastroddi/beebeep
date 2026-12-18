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

#include "TrayCornerPlace.h"

#include <algorithm>

namespace
{
  constexpr int c_marginPx = 8;
  constexpr int c_ordinaryTaskbarPx = 48; // Windows 11's, in device-independent pixels; the others' are lower
}

QPoint TrayCornerPlace::positionOf( const ScreenArea& screen, const QRect& tray, const QSize& size, bool right_to_left ) noexcept
{
  const QRect& whole = screen.geometry;
  const QRect available = screen.available.isEmpty() ? whole : screen.available;
  const int reserved_left = available.left() - whole.left();
  const int reserved_top = available.top() - whole.top();
  const int reserved_right = whole.right() - available.right();
  const int reserved_bottom = whole.bottom() - available.bottom();
  const int widest = std::max( { reserved_left, reserved_top, reserved_right, reserved_bottom } );

  bool at_left = right_to_left;
  bool at_top = false;
  int lift = 0;
  if( !tray.isEmpty() && whole.intersects( tray ) )
  {
    at_left = tray.center().x() < whole.center().x();
    at_top = tray.center().y() < whole.center().y();
  }
  else if( widest <= 0 )
  {
    lift = c_ordinaryTaskbarPx;
  }
  else if( widest > reserved_bottom )
  {
    at_top = widest == reserved_top;
    if( !at_top )
      at_left = widest == reserved_left;
  }

  int x = at_left ? available.left() + c_marginPx : available.right() + 1 - size.width() - c_marginPx;
  int y = at_top ? available.top() + c_marginPx : available.bottom() + 1 - size.height() - c_marginPx - lift;
  if( !tray.isEmpty() && QRect( QPoint( x, y ), size ).intersects( tray ) )
    y = at_top ? tray.bottom() + 1 + c_marginPx : tray.top() - size.height() - c_marginPx; // a taskbar that hides itself, shown now
  x = std::max( available.left(), std::min( x, available.right() + 1 - size.width() ) );
  y = std::max( available.top(), std::min( y, available.bottom() + 1 - size.height() ) );
  return { x, y };
}
