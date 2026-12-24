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

// Whether a chat may have a window of its own, on a computer -- pushed from
// SettingsGeneralScreen.qml (ChatWindows/Enabled, ChatWindowsSetting). Off
// by default, and with it off nothing anywhere speaks of it: no icon in a
// chat's header, no entry in a row's menu. Applies on tap; turned off with
// windows open, they close as with their own button (ChatWindows). On, the
// two options under it show: every chat in its window, the layout kept.
Item
{
  id: chat_windows_screen

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "Chats in their own window" )
      onBackRequested: chat_windows_screen.StackView.view.back()
    }

    Flickable
    {
      Layout.fillWidth: true
      Layout.fillHeight: true
      contentWidth: width
      contentHeight: content_column.implicitHeight + 32
      clip: true

      ColumnLayout
      {
        id: content_column
        // At most its stack's readable width, centred: cards do not stretch across a wide window.
        width: Math.min( parent.width - 32, chat_windows_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 16
        spacing: 14

        SettingsSection
        {
          Layout.fillWidth: true

          // Either row may be the administrator's (beebeep.rc): ChatWindowsSetting says which.
          SettingsRow
          {
            objectName: "allowChatWindowsRow"
            iconName: "window-detach"
            title: qsTr( "Allow chats to be detached into their own window" )
            subtitle: qsTr( "An icon at the top of each chat detaches it from the main window, and brings it back" )
            lockedByAdministrator: chatWindowsSetting !== null && chatWindowsSetting.enabledLocked
            showDivider: chatWindowsSetting !== null && chatWindowsSetting.enabled
            trailing: ToggleSwitch
            {
              objectName: "chatWindowsSwitch"
              Accessible.name: qsTr( "Allow chats to be detached into their own window" ) // the row's title: the switch has no text of its own
              checked: chatWindowsSetting !== null && chatWindowsSetting.enabled
              onToggled: chatWindowsSetting.enabled = checked
            }
          }

          SettingsRow
          {
            objectName: "everyChatRow"
            visible: chatWindowsSetting !== null && chatWindowsSetting.enabled
            lockedByAdministrator: chatWindowsSetting !== null && chatWindowsSetting.everyChatLocked
            iconName: "chat"
            title: qsTr( "Open every chat in its own window" )
            trailing: ToggleSwitch
            {
              objectName: "everyChatSwitch"
              Accessible.name: qsTr( "Open every chat in its own window" )
              checked: chatWindowsSetting !== null && chatWindowsSetting.everyChat
              onToggled: chatWindowsSetting.everyChat = checked
            }
          }

          SettingsRow
          {
            objectName: "restoreLayoutRow"
            visible: chatWindowsSetting !== null && chatWindowsSetting.enabled
            iconName: "app-window"
            title: qsTr( "Remember the state of the windows and their position" )
            subtitle: qsTr( "The chats you detached open in their own window, where you left them" )
            showDivider: false
            trailing: ToggleSwitch
            {
              objectName: "restoreLayoutSwitch"
              Accessible.name: qsTr( "Remember the state of the windows and their position" )
              checked: chatWindowsSetting !== null && chatWindowsSetting.restoresLayout
              onToggled: chatWindowsSetting.restoresLayout = checked
            }
          }
        }
      }
    }
  }
}
