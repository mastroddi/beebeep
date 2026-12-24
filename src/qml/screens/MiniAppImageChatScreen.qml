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

// Which chat a picture made in a Mini App goes in, when the Mini App was
// opened from no chat: pushed by Shell.qml in the Apps tab. One tap
// chooses, and the picture waits in that chat's strip: nothing is sent
// from here. Left without a choice, by Back or by a change of page, it is
// the person's no; the page behind it gone, it goes by itself.
Item
{
  id: mini_app_image_chat_screen

  property string sessionId: ""
  property bool chosen: false

  signal chatChosen( var chat_id )

  function leave()
  {
    const stack = mini_app_image_chat_screen.StackView.view
    if( stack && stack.currentItem === mini_app_image_chat_screen )
      stack.back()
  }

  Component.onDestruction:
  {
    if( !mini_app_image_chat_screen.chosen )
      miniAppImages.decline( mini_app_image_chat_screen.sessionId )
  }

  Connections
  {
    target: miniAppImages
    function onImageWithdrawn( session_id )
    {
      if( session_id === mini_app_image_chat_screen.sessionId )
        mini_app_image_chat_screen.leave()
    }
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      //: The title of a page: which chat a picture made in a Mini App goes in.
      title: qsTr( "Choose a chat" )
      onBackRequested: mini_app_image_chat_screen.leave()
    }

    RecipientPicker
    {
      objectName: "miniAppImagePicker"
      Layout.fillWidth: true
      Layout.maximumWidth: mini_app_image_chat_screen.StackView.view?.readableWidth ?? Number.POSITIVE_INFINITY // centred, as every page's cards
      Layout.alignment: Qt.AlignHCenter
      Layout.fillHeight: true
      onRecipientChosen: function( chat_id )
      {
        if( mini_app_image_chat_screen.chosen )
          return // a second tap while the page slides away
        mini_app_image_chat_screen.chosen = true
        mini_app_image_chat_screen.leave()
        mini_app_image_chat_screen.chatChosen( chat_id )
      }
    }
  }
}
