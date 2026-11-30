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

import QtQuick

// One cell of a honeycomb: a hexagon with a corner up, as tall as its box
// and centered in it, filled and/or outlined. A decoration, silent for a
// screen reader. Drawn once and again only when its size or colors change:
// animate its opacity or scale, never its colors.
Canvas
{
  id: hexagon

  property color color: "transparent"
  property color borderColor: "transparent"
  property real borderWidth: 0

  Accessible.ignored: true

  onColorChanged: requestPaint()
  onBorderColorChanged: requestPaint()
  onBorderWidthChanged: requestPaint()
  onWidthChanged: requestPaint()
  onHeightChanged: requestPaint()

  onPaint:
  {
    const ctx = getContext( "2d" );
    ctx.reset();

    // The border stays inside the box: half of it falls outside the path.
    const radius = Math.min( height / 2, width / Math.sqrt( 3 ) ) - hexagon.borderWidth / 2;
    if( radius <= 0 )
      return;

    const center_x = width / 2;
    const center_y = height / 2;
    const half_width = radius * Math.sqrt( 3 ) / 2;

    ctx.beginPath();
    ctx.moveTo( center_x, center_y - radius );
    ctx.lineTo( center_x + half_width, center_y - radius / 2 );
    ctx.lineTo( center_x + half_width, center_y + radius / 2 );
    ctx.lineTo( center_x, center_y + radius );
    ctx.lineTo( center_x - half_width, center_y + radius / 2 );
    ctx.lineTo( center_x - half_width, center_y - radius / 2 );
    ctx.closePath();

    if( hexagon.color.a > 0 )
    {
      ctx.fillStyle = hexagon.color;
      ctx.fill();
    }

    if( hexagon.borderWidth > 0 && hexagon.borderColor.a > 0 )
    {
      ctx.strokeStyle = hexagon.borderColor;
      ctx.lineWidth = hexagon.borderWidth;
      ctx.lineJoin = "round";
      ctx.stroke();
    }
  }
}
