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

// The colour of what we draw in a style's own MenuItem (a mark, an icon):
// the one its label has. Only a style that paints the highlighted entry with
// the accent (Fusion) changes the label on it; FluentWinUI3 lights the entry
// hardly at all and keeps the label, so the colour meant for the accent
// vanished there. **Deliberately read from the background**: it is what the
// ink stands on, whatever the style.
function of( item )
{
  const background = item.background ? item.background[ "color" ] : undefined
  return item.highlighted && background !== undefined && Qt.colorEqual( background, item.palette.highlight )
    ? item.palette.highlightedText : item.palette.text
}
