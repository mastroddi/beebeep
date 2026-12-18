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
import "../components"

// The Settings tab's list (Shell.qml), on a computer or a tablet: its
// sections (SettingsSectionList.qml), each a page of its own
// (Settings*Screen.qml, built on SettingsPage.qml), as on an iPad. On a
// phone there is no Settings tab: the same sections are listed inside You
// (YouScreen.qml), as WhatsApp's "You" tab does.
//
// A section opens in the tab's right column: beside the list on a wide
// window, where the section shown is lit and no row has a chevron (the lit
// row says it, as an iPad's sidebar does) and the first section is open
// from the start (TabPane.firstDetailSource); over the list on a narrow
// one, with its chevron and Back. **A section that is one page opens that
// page itself**: Automation the Console, About the credits -- no one-row
// page in between.
Item
{
  id: settings_screen

  readonly property bool besideDetail: settings_screen.StackView.view?.besideDetail ?? false
  /** The objectName of the page open beside the list, "" for none (or a narrow window). */
  readonly property string openSection: settings_screen.besideDetail && settings_screen.StackView.view.detailRoot
                                        ? settings_screen.StackView.view.detailRoot.objectName : ""

  // The header is the title alone: its height lines up the page's header beside it.
  Binding
  {
    when: settings_screen.StackView.view !== null
    target: settings_screen.StackView.view
    property: "listHeaderHeight"
    value: settings_header.height
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    ScreenHeader
    {
      id: settings_header
      Layout.fillWidth: true
      title: qsTr( "Settings" )
    }

    Flickable
    {
      id: settings_list_flickable
      Layout.fillWidth: true
      Layout.fillHeight: true
      contentWidth: width
      contentHeight: content_column.implicitHeight + 28
      clip: true
      // On a computer in sight while the list overflows, a phone's with the finger (PageScrollBar.qml).
      ScrollBar.vertical: PageScrollBar { objectName: "settingsListScrollBar"; flickable: settings_list_flickable }

      ColumnLayout
      {
        id: content_column
        // At most its stack's readable width, centred: cards do not stretch across a wide window.
        width: Math.min( parent.width - 32, settings_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 12
        spacing: 18

        SettingsSectionList
        {
          Layout.fillWidth: true
          besideDetail: settings_screen.besideDetail
          openSection: settings_screen.openSection
          onSectionChosen: function( page ) { settings_screen.StackView.view.showDetail( page ) }
        }
      }
    }
  }
}
