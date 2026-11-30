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

// A honeycomb as a background: thin cell walls over the whole item, a few
// cells lit, the whole fading out towards the bottom so the texts under it
// stay on a plain ground. Transparent elsewhere: the ground is whatever is
// behind it. A decoration, silent for a screen reader.
//
// **Deliberately cells of a fixed size**: a larger item shows more cells,
// never larger ones, so the comb looks the same on a phone and in a wide
// desktop window. The comb is centered horizontally (a column of cells on
// the middle axis), so what is centered over it stays aligned to it
// whatever the width.
//
// **Deliberately one static drawing**: painted once and again only when
// the size or a property changes, never animated.
Canvas
{
  id: honeycomb

  /** Center to corner of one cell. */
  property real cellRadius: 28

  property color lineColor: "transparent"
  property real lineWidth: 1.2

  /** The color of the lit cells, each drawn at its own strength. */
  property color litColor: "transparent"

  /**
   * The lit cells: where each one is, as a fraction of the width and of the
   * height, and how strong (its opacity). Each lights the cell nearest to
   * its place, so the same list serves any size; two that fall on one cell
   * light it once.
   */
  property var litCells: [
    { x: 0.19, y: 0.03, strength: 0.16 },
    { x: 0.87, y: 0.08, strength: 0.16 },
    { x: 0.81, y: 0.13, strength: 1.0 },
    { x: 0.12, y: 0.18, strength: 0.16 },
    { x: 0.93, y: 0.23, strength: 0.16 },
    { x: 0.25, y: 0.28, strength: 0.55 },
    { x: 0.06, y: 0.43, strength: 0.16 },
    { x: 0.87, y: 0.48, strength: 0.16 }
  ]

  /** Where the comb starts to fade and where it is gone, as fractions of the height. */
  property real fadeStart: 0.5
  property real fadeEnd: 0.78

  /**
   * A hexagonal hole in the comb (center, and center to corner): what sits
   * there, a larger cell, is drawn by someone else on the bare ground. No
   * cell is lit where it would touch the hole.
   */
  property point holeCenter: Qt.point( 0, 0 )
  property real holeRadius: 0

  /** No cell is lit where it would touch this area: a text over the comb. */
  property rect quietArea: Qt.rect( 0, 0, 0, 0 )

  Accessible.ignored: true

  onCellRadiusChanged: requestPaint()
  onLineColorChanged: requestPaint()
  onLineWidthChanged: requestPaint()
  onLitColorChanged: requestPaint()
  onLitCellsChanged: requestPaint()
  onFadeStartChanged: requestPaint()
  onFadeEndChanged: requestPaint()
  onHoleCenterChanged: requestPaint()
  onHoleRadiusChanged: requestPaint()
  onQuietAreaChanged: requestPaint()
  onWidthChanged: requestPaint()
  onHeightChanged: requestPaint()

  /** Adds to the current path of ctx a hexagon with a corner up. */
  function addCell( ctx, center_x, center_y, radius )
  {
    const half_width = radius * Math.sqrt( 3 ) / 2;
    ctx.moveTo( center_x, center_y - radius );
    ctx.lineTo( center_x + half_width, center_y - radius / 2 );
    ctx.lineTo( center_x + half_width, center_y + radius / 2 );
    ctx.lineTo( center_x, center_y + radius );
    ctx.lineTo( center_x - half_width, center_y + radius / 2 );
    ctx.lineTo( center_x - half_width, center_y - radius / 2 );
    ctx.closePath();
  }

  /** Whether the cell centered there may be lit: clear of the hole and of the quiet area. */
  function mayBeLit( center_x, center_y )
  {
    const half_width = cellRadius * Math.sqrt( 3 ) / 2;
    if( holeRadius > 0 && Math.hypot( center_x - holeCenter.x, center_y - holeCenter.y ) < holeRadius + cellRadius )
      return false;
    if( quietArea.width > 0 && quietArea.height > 0
        && center_x + half_width > quietArea.x && center_x - half_width < quietArea.x + quietArea.width
        && center_y + cellRadius > quietArea.y && center_y - cellRadius < quietArea.y + quietArea.height )
      return false;
    return true;
  }

  onPaint:
  {
    const ctx = getContext( "2d" );
    ctx.reset();
    if( width <= 0 || height <= 0 || cellRadius <= 0 )
      return;

    const column_step = cellRadius * Math.sqrt( 3 ); // a cell's width
    const row_step = cellRadius * 1.5;
    const middle = width / 2;

    // The lit cells first, the walls over them. A row every other one is
    // shifted by half a cell.
    const lit = {};
    for( let i = 0; i < litCells.length; ++i )
    {
      const cell = litCells[ i ];
      const row = Math.max( 0, Math.round( ( cell.y * height - cellRadius ) / row_step ) );
      const shift = row % 2 === 1 ? 0.5 : 0;
      const column = Math.round( ( cell.x * width - middle ) / column_step - shift ) + shift;
      const key = row + ":" + column;
      const center_x = middle + column * column_step;
      const center_y = cellRadius + row * row_step;
      if( lit[ key ] || !mayBeLit( center_x, center_y ) )
        continue;
      lit[ key ] = true;
      ctx.globalAlpha = cell.strength;
      ctx.fillStyle = litColor;
      ctx.beginPath();
      addCell( ctx, center_x, center_y, cellRadius );
      ctx.fill();
    }
    ctx.globalAlpha = 1;

    // The walls: for every cell its left side and the two above, which
    // together draw every wall once. Nothing below where the comb is gone.
    const last_row = Math.ceil( ( height * Math.min( 1, fadeEnd ) + cellRadius ) / row_step );
    const columns = Math.ceil( middle / column_step ) + 1;
    ctx.strokeStyle = lineColor;
    ctx.lineWidth = lineWidth;
    ctx.lineJoin = "round";
    ctx.beginPath();
    for( let row = 0; row <= last_row; ++row )
    {
      const center_y = cellRadius + row * row_step;
      const offset = row % 2 === 1 ? column_step / 2 : 0;
      for( let column = -columns; column <= columns; ++column )
      {
        const center_x = middle + offset + column * column_step;
        ctx.moveTo( center_x - column_step / 2, center_y + cellRadius / 2 );
        ctx.lineTo( center_x - column_step / 2, center_y - cellRadius / 2 );
        ctx.lineTo( center_x, center_y - cellRadius );
        ctx.lineTo( center_x + column_step / 2, center_y - cellRadius / 2 );
      }
    }
    ctx.stroke();

    // The fade: what is drawn keeps only as much as this gradient is opaque.
    const fade = ctx.createLinearGradient( 0, 0, 0, height );
    fade.addColorStop( 0, "rgba(0, 0, 0, 1)" );
    fade.addColorStop( Math.max( 0, Math.min( 1, fadeStart ) ), "rgba(0, 0, 0, 1)" );
    fade.addColorStop( Math.max( 0, Math.min( 1, fadeEnd ) ), "rgba(0, 0, 0, 0)" );
    fade.addColorStop( 1, "rgba(0, 0, 0, 0)" );
    ctx.globalCompositeOperation = "destination-in";
    ctx.fillStyle = fade;
    ctx.fillRect( 0, 0, width, height );

    if( holeRadius > 0 )
    {
      ctx.globalCompositeOperation = "destination-out";
      ctx.fillStyle = "rgba(0, 0, 0, 1)";
      ctx.beginPath();
      addCell( ctx, holeCenter.x, holeCenter.y, holeRadius );
      ctx.fill();
    }
  }
}
