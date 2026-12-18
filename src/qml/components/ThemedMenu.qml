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

// A Menu whose entries are the style's own (MenuItem, RadioMenuItem,
// MenuSeparator), in the theme's colours. Not for a menu whose entries draw
// themselves from theme.* (CardMenuItem, AppMenuItem): a plain Menu is right there.
// **Deliberately sets a palette role of its own, again at every opening**:
// Qt hands a window's changed palette on to its popups only when the window
// is an ApplicationWindow, and ours is a Window (ThemedWindow.qml). A popup
// kept the colours it read first, so after a change of the theme the words
// were dark on dark, or light on light. Setting one of its own roles makes
// Qt read the window's palette again, all of it.
Menu
{
  id: themed_menu

  palette.window: theme.surfaceColor
  onAboutToShow: palette.window = Qt.binding( () => theme.surfaceColor )
}
