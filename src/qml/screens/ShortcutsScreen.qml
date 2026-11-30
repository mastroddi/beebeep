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

// BeeBEEP's own keyboard shortcuts, pushed from SettingsGeneralScreen.qml's
// "Keyboard shortcuts" row on the desktop: a switch, off by default, and
// one row per own action showing its key. Tapping a row listens for the
// next key; Escape gives up; "Reset" brings the default back.
// ShortcutSettings refuses a key without Ctrl, Alt or Meta, and one
// another own action already has. The platform's standard keys (Quit,
// Find, Settings) are not listed: they always work.
Item
{
  id: shortcuts_screen

  /** The own action whose key is being listened for, empty when none. */
  property string capturingId: ""
  property string refusal: ""
  /** Bumped by shortcutSettings.keysChanged, so the keys shown stay plain bindings. */
  property int keysRevision: 0

  function actionLabel( action_id )
  {
    if( action_id === "HideToTray" )
      return appActions.hide.text
    if( action_id === "PresetMessages" )
      return appActions.presetMessages.text
    return action_id
  }

  Connections
  {
    target: shortcutSettings
    function onKeysChanged() { shortcuts_screen.keysRevision++ }
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "Keyboard shortcuts" )
      onBackRequested: shortcuts_screen.StackView.view.back()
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
        width: Math.min( parent.width - 32, shortcuts_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 16
        spacing: 14

        Label
        {
          textFormat: Text.PlainText
          Layout.fillWidth: true
          Layout.leftMargin: 4
          Layout.rightMargin: 4
          wrapMode: Text.WordWrap
          color: theme.textSecondaryColor
          text: qsTr( "BeeBEEP's own shortcuts work only if you turn them on. The usual keys of your system, like the one to quit, always work." )
        }

        SettingsSection
        {
          Layout.fillWidth: true

          SettingsRow
          {
            iconName: "settings"
            title: qsTr( "Use BeeBEEP's own shortcuts" )
            trailing: ToggleSwitch
            {
              Accessible.name: qsTr( "Use BeeBEEP's own shortcuts" ) // the row's title: the switch has no text of its own
              checked: shortcutSettings.enabled
              onToggled: shortcutSettings.enabled = checked
            }
          }
        }

        SettingsSection
        {
          Layout.fillWidth: true

          Repeater
          {
            model: shortcutSettings.actionIds

            delegate: SettingsRow
            {
              id: shortcut_row
              required property string modelData
              readonly property bool capturing: shortcuts_screen.capturingId === modelData
              navigates: true
              title: shortcuts_screen.actionLabel( modelData )
              // The key under the title, not beside it: "Reset" takes the right side.
              subtitle: { shortcuts_screen.keysRevision; return capturing ? qsTr( "Press the new keys, or Escape to cancel" ) : shortcutSettings.keyText( modelData ) }
              onClicked:
              {
                shortcuts_screen.refusal = ""
                shortcuts_screen.capturingId = modelData
                key_catcher.forceActiveFocus()
              }
              trailing: ActionButton
              {
                objectName: "shortcutResetButton"
                visible: { shortcuts_screen.keysRevision; return shortcutSettings.isCustomized( shortcut_row.modelData ) }
                text: qsTr( "Reset" )
                onClicked: shortcutSettings.resetKey( shortcut_row.modelData )
              }
            }
          }
        }

        PlainLabel
        {
          Layout.fillWidth: true
          Layout.leftMargin: 4
          visible: shortcuts_screen.refusal.length > 0
          wrapMode: Text.WordWrap
          color: theme.dangerColor
          text: shortcuts_screen.refusal
        }
      }
    }
  }

  // Takes the next key while a row is listening; a lone modifier waits for
  // the key it goes with.
  Item
  {
    id: key_catcher
    focus: shortcuts_screen.capturingId.length > 0
    Keys.onPressed: function( event )
    {
      if( shortcuts_screen.capturingId.length === 0 )
        return
      event.accepted = true
      if( event.key === Qt.Key_Escape )
      {
        shortcuts_screen.capturingId = ""
        return
      }
      if( event.key === Qt.Key_Control || event.key === Qt.Key_Shift || event.key === Qt.Key_Alt || event.key === Qt.Key_Meta )
        return
      if( shortcutSettings.setKey( shortcuts_screen.capturingId, event.key, event.modifiers ) )
        shortcuts_screen.refusal = ""
      else
        //: The shortcut chosen was refused. Use the key names as printed on a keyboard of that language.
        shortcuts_screen.refusal = qsTr( "Not taken: use Ctrl, Alt or Meta with a key, and one no other BeeBEEP shortcut has." )
      shortcuts_screen.capturingId = ""
    }
  }
}
