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

// A Switch whose label wraps onto more lines instead of running past the
// right edge or eliding. Give it a width (Layout.fillWidth: true inside a
// Layout, or an explicit width) -- the label wraps at whatever is left
// after the indicator.
//
// **Deliberately tweaks the style's own label rather than replacing
// contentItem**: Main.cpp picks a different Qt Quick Controls style per
// platform (Material, iOS, macOS, FluentWinUI3, Fusion), each positioning
// and coloring its label differently. Material, FluentWinUI3 and Fusion
// (checked in Qt 6.8.3's and 6.12.0's own style sources) all draw it as a plain Text
// with its padding on the Text itself, so switching that Text to WordWrap
// keeps the style's own padding, colors, disabled look and click-on-label
// behavior. iOS and macOS were not checked (no such Qt install here); a
// style whose label is not a Text only gets two unused dynamic properties
// and keeps its default eliding label. Text's implicitHeight follows the wrapped
// lines, so the Switch grows taller by itself.
ToggleSwitch // named: by each use, its text
{
  Component.onCompleted:
  {
    contentItem.wrapMode = Text.WordWrap
    contentItem.elide = Text.ElideNone
  }
}
