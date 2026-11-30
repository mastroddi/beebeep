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

// The file of a UI icon by its name, for the platform the theme reads:
// on iOS and macOS a name with a glyph of their own -- the horizontal
// "more", the iOS share -- takes its "-apple" variant. **One place for
// every way an icon is drawn**: Icon (through IconImageProvider),
// IconButton, ActionButton and a menu's rows ask here, so a platform's
// glyph is never missed in one of them; on iOS and macOS every one of
// them goes through IconImageProvider, which asks the system's own
// symbols first.

const c_appleVariants = [ "more", "export" ]

/** The name drawn for name on platform: "<name>-apple" where Apple has its own glyph, name otherwise. */
function nameFor( name, platform )
{
  if( ( platform === "ios" || platform === "macos" ) && c_appleVariants.indexOf( name ) >= 0 )
    return name + "-apple"
  return name
}

/** True on the platforms whose own symbols draw our icons (SF Symbols), through IconImageProvider. */
function usesSystemSymbols( platform )
{
  return platform === "ios" || platform === "macos"
}

/**
 * The URL of the icon called name on platform; empty for no name. On iOS
 * and macOS IconImageProvider's ("image://icon/<name>/black"), which draws
 * the system's symbol where IconSystemNames has one and the SVG otherwise;
 * a control's icon.color tints it as it tints the SVG. Elsewhere the SVG
 * itself.
 */
function source( name, platform )
{
  if( name.length === 0 )
    return ""
  if( usesSystemSymbols( platform ) )
    return "image://icon/" + nameFor( name, platform ) + "/%23000000"
  return "qrc:/icons/" + nameFor( name, platform ) + ".svg"
}
