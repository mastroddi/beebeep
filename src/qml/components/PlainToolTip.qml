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

// A ToolTip whose words are shown as written: for a tooltip whose text is
// data -- a name, a file name, an app's description -- in place of the
// attached ToolTip.text. Set plainText, never text.
//
// **The style's own content item, made plain before it gets any words**:
// it is a Text in AutoText, which renders markup and fetches an <img> (see
// PlainLabel.qml), and a text it holds at creation is laid out -- and its
// image fetched -- before a later textFormat could help. So text is bound
// to plainText only once the format is set. Not a content item of our own:
// each style colours its tooltip its own way.
// **The palette read again at every opening**, by setting a role of its own,
// as ThemedMenu.qml does: a popup of a window that is no ApplicationWindow
// keeps the colours it read first, across a change of the theme.
ToolTip
{
  id: plain_tool_tip

  /** The words, shown as written. */
  property string plainText

  palette.window: theme.surfaceColor
  onAboutToShow: palette.window = Qt.binding( () => theme.surfaceColor )

  Component.onCompleted:
  {
    if( contentItem && contentItem.textFormat !== undefined )
      contentItem.textFormat = Text.PlainText
    text = Qt.binding( () => plain_tool_tip.plainText )
  }
}
