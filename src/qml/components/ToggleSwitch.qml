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
import QtQuick.Controls

// The app's Switch: the style's own track and handle, the tap as tall as
// the platform asks (theme.touchTargetSize: 48 on Android, 44 elsewhere).
// Fusion and Basic draw a 28-tall switch, Material a 48-tall one; each
// centres its indicator in the height it is given, so only the room around
// the track grows, never the track.
//
// **Deliberately the styles' own height formula, restated**: implicitHeight
// replaced loses the style's binding, so the same three terms are read here
// with the minimum beside them. drawnHeight is that formula alone, for a
// row that lays itself out by what is seen (SettingsRow).
//
// **Deliberately dimmed to half when disabled**, as ActionButton is, in
// every style: a switch that cannot be moved must not read as one that can.
// The dim is not colour alone: the handle keeps its place (on or off is
// still read), and the whole control fades, its text with it.
Switch // named: by each use, Accessible.name or its text
{
  /** The height the style alone would give: what the eye sees of the control. */
  readonly property real drawnHeight: Math.max( implicitBackgroundHeight + topInset + bottomInset,
                                                implicitContentHeight + topPadding + bottomPadding,
                                                implicitIndicatorHeight + topPadding + bottomPadding )

  implicitHeight: Math.max( theme.touchTargetSize, drawnHeight )
  opacity: enabled ? 1 : 0.5
}
