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
import QtQuick.Layouts

// One section of Settings as a page of its own (SettingsScreen.qml lists
// them): a PageHeader with the section's name, then its cards in one
// scrolling column, at most the stack's readable width and centred. A
// section's file is this page with its cards as children; a row that opens
// a further page pushes it over this one in the same column, so Back
// returns to the section.
//
// The page sits in the Settings tab's right column: beside the list on a
// wide window, where its header has no Back and meets the list's header;
// over the list on a narrow one, where Back returns to the list.
Item
{
  id: settings_page

  property alias title: page_header.title
  /** The section's cards (SettingsSection), top to bottom. */
  default property alias content: content_column.data

  /** Scrolls card -- one of the page's cards -- to the top of the view, as far as the page goes. */
  function scrollToCard( card )
  {
    settings_flickable.contentY = Math.max( 0, Math.min( content_column.y + card.y - 12, settings_flickable.contentHeight - settings_flickable.height ) )
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      id: page_header
      Layout.fillWidth: true
      hidesBackBesideList: true
      onBackRequested: settings_page.StackView.view.back()
    }

    Flickable
    {
      id: settings_flickable
      Layout.fillWidth: true
      Layout.fillHeight: true
      contentWidth: width
      contentHeight: content_column.implicitHeight + 28
      clip: true
      // On a computer in sight while the list overflows, a phone's with the finger (PageScrollBar.qml).
      ScrollBar.vertical: PageScrollBar { objectName: "settingsPageScrollBar"; flickable: settings_flickable }

      ColumnLayout
      {
        id: content_column
        // At most its stack's readable width, centred: cards do not stretch across a wide window.
        width: Math.min( parent.width - 32, settings_page.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 12
        spacing: 18
      }
    }
  }
}
