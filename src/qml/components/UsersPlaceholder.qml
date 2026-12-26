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

// The Users tab's right column while it holds nothing, on a wide window
// (TabPane.qml's placeholderSource). Someone who has met nobody yet reads
// the first-contact explanation here, beside the empty list
// (FirstContactPanel.qml); with users listed, a tap opens a chat, so the
// column points at the one way it fills: the (i) beside a user, drawn
// inside the sentence as the row shows it.
Item
{
  id: users_placeholder

  /** The TabPane this column belongs to: "Add a user" opens its page there. */
  property Item pane: null

  FirstContactPanel
  {
    objectName: "firstContactPanelBeside"
    anchors.fill: parent
    visible: userListModel.count === 0
    onAddUserRequested: function( host_prefix )
    {
      if( users_placeholder.pane )
        users_placeholder.pane.showPage( Qt.resolvedUrl( "../screens/SearchUsersScreen.qml" ), { hostPrefix: host_prefix } )
    }
  }

  Column
  {
    anchors.centerIn: parent
    visible: userListModel.count > 0
    spacing: 14
    width: Math.min( parent.width * 0.7, 360 )

    Image
    {
      anchors.horizontalCenter: parent.horizontalCenter
      width: 96
      height: 96
      source: theme.dark ? "qrc:/icons/beebeep-dark.svg" : "qrc:/icons/beebeep.svg"
      sourceSize: Qt.size( 96 * Screen.devicePixelRatio, 96 * Screen.devicePixelRatio )
      fillMode: Image.PreserveAspectFit
      opacity: 0.85
      Accessible.ignored: true
    }

    Label
    {
      objectName: "usersPlaceholderLine"
      readonly property int iconSize: Math.round( font.pixelSize * 1.25 )
      width: parent.width
      horizontalAlignment: Text.AlignHCenter
      wrapMode: Text.WordWrap
      textFormat: Text.StyledText // styled: our own words, and an icon of ours
      color: theme.textSecondaryColor
      //: %1 is an inline icon (an image tag), not text: keep it exactly.
      text: qsTr( "Use %1 beside a user to see their details." )
        .arg( "<img src=\"image://icon/info/" + encodeURIComponent( theme.accentColor.toString() ) + "\" width=\""
              + iconSize + "\" height=\"" + iconSize + "\" align=\"middle\">" )
      //: %1 is an inline icon (an image tag), not text: keep it exactly.
      Accessible.name: qsTr( "Use %1 beside a user to see their details." ).arg( qsTr( "View details" ) )
    }
  }
}
