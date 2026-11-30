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

.pragma library

// The network question's colours, from the theme's three network tokens:
// each page its own (the first, the second, the third, then the first
// again), and what is drawn with it. **Derived here, not three tokens
// more each**: a soft fill is the colour faint on the page's ground, the
// icon in it the colour itself on the dark theme and darkened on the light
// one, where honey on its own soft fill would not reach 3:1.

/** The network colour for page index (from 0). */
function base( theme, index )
{
  const colors = [ theme.networkFirstColor, theme.networkSecondColor, theme.networkThirdColor ]
  return colors[ ( ( index % 3 ) + 3 ) % 3 ]
}

/** The soft fill of the page's hexagon and of its "now" cell in the counter. */
function soft( theme, index )
{
  return Qt.tint( theme.backgroundColor, Qt.alpha( base( theme, index ), theme.dark ? 0.22 : 0.16 ) )
}

/** The icon drawn on soft(): the kind of network. */
function ink( theme, index )
{
  return theme.dark ? base( theme, index ) : Qt.darker( base( theme, index ), 1.6 )
}

/** The check drawn on base() itself, a done cell in the counter: dark on a light colour, light on a dark one. */
function onBase( theme, index )
{
  const color = base( theme, index )
  const linear = function( channel ) { return channel <= 0.03928 ? channel / 12.92 : Math.pow( ( channel + 0.055 ) / 1.055, 2.4 ) }
  const luminance = 0.2126 * linear( color.r ) + 0.7152 * linear( color.g ) + 0.0722 * linear( color.b )
  if( luminance <= 0.35 )
    return theme.textOnAccentColor
  return theme.dark ? theme.textOnAccentColor : theme.textOnHoneyColor
}

/** A neutral soft fill: the public place's tile, the range's pill. */
function neutral( theme )
{
  return Qt.tint( theme.surfaceColor, Qt.alpha( theme.textSecondaryColor, 0.14 ) )
}
