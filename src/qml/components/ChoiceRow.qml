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

// One option on a choice sub-page (RelayModeScreen.qml,
// ThemeModeScreen.qml) or inside a card (GroupRulesCard.qml): a radio
// ring, the option's title (tagged "(default)" when it is the platform
// default) over its full description, the whole row tappable. Drawn by
// hand rather than a RadioButton so the description sits under the title
// inside the same hit area on every style, and so the ring follows the
// theme exactly -- a style's own radio may draw checked and unchecked
// almost alike in the dark theme. The bottom divider is managed by the
// enclosing SettingsSection.
//
// **An AbstractButton, not an Item with a MouseArea**: a screen reader
// reads a radio button named by its title, the description after it, its
// state checked or not, and presses it as a tap does; Tab reaches it and
// Space or Enter picks it, with the accent ring for the keyboard only.
// `checked` is the page's to bind (never toggled by the button itself:
// the page decides what is picked).
//
// **Set by the administrator** (lockedByAdministrator), as SettingsRow:
// greyed, the ring at half, the AdministratorMark at the end, its words on a hover or a tap,
// read first in the description. A catcher over the whole row takes the
// tap, so the button's own clicked() never comes: a locked choice does
// nothing else, whatever the page wired to it.
AbstractButton
{
  id: choice_row

  property string title
  property string description
  property bool isDefault: false
  /** Managed by SettingsSection -- off on the card's last visible row. */
  property bool showDivider: true
  property bool dividerHooked: false
  /** Tapped, and what it does is being worked out: a turning ring in place of the choice's own. */
  property bool busy: false
  /** Set by the administrator (beebeep.rc): greyed, the mark and its words on a hover or a tap, never picked by one. */
  property bool lockedByAdministrator: false

  /** What the platform's tap minimum adds to a one-line row (46 drawn, 48 on Android): split above and below. */
  readonly property real hitGrowth: Math.max( 0, theme.touchTargetSize - content_row.implicitHeight - 24 )

  Layout.fillWidth: true
  implicitHeight: content_row.implicitHeight + 24 + hitGrowth
  padding: 0
  checkable: true // its own state, the one Windows hears; the owner decides the choice, so a tap's own turn is undone
  onToggled: toggle()
  focusPolicy: Qt.StrongFocus
  background: null
  Accessible.role: Accessible.RadioButton
  Accessible.name: choice_row.title
  Accessible.description: choice_row.lockedByAdministrator
                          ? administrator_mark.explanation + ( choice_row.description.length > 0 ? " " + choice_row.description : "" )
                          : choice_row.description
  Accessible.focusable: true
  Accessible.onPressAction: choice_row.lockedByAdministrator ? administrator_mark.show() : choice_row.clicked()
  Keys.onReturnPressed: choice_row.lockedByAdministrator ? administrator_mark.show() : choice_row.clicked()
  Keys.onEnterPressed: choice_row.lockedByAdministrator ? administrator_mark.show() : choice_row.clicked()
  Keys.onSpacePressed: ( event ) => { if( choice_row.lockedByAdministrator ) administrator_mark.show(); else event.accepted = false }

  Rectangle
  {
    anchors.fill: parent
    color: choice_row.down ? theme.accentSoftColor : "transparent"
  }

  MouseArea
  {
    id: administrator_catcher
    objectName: "administratorTapCatcher"
    anchors.fill: parent
    z: 1
    enabled: choice_row.lockedByAdministrator
    hoverEnabled: true
    onClicked: administrator_mark.show()
  }

  RowLayout
  {
    id: content_row
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.top: parent.top
    anchors.leftMargin: 14
    anchors.rightMargin: 14
    anchors.topMargin: 12 + choice_row.hitGrowth / 2
    spacing: 14

    Rectangle
    {
      objectName: "choiceRowRing"
      // Locked: the ring at half, as a disabled switch; the administrator's mark stays whole.
      opacity: choice_row.lockedByAdministrator ? 0.5 : 1
      Layout.preferredWidth: 22
      Layout.preferredHeight: 22
      Layout.alignment: Qt.AlignTop
      radius: 11
      color: "transparent"
      border.width: choice_row.busy ? 0 : 2
      border.color: choice_row.checked ? theme.accentColor : theme.textDisabledColor

      BusyIndicator
      {
        objectName: "choiceRowBusy"
        anchors.centerIn: parent
        visible: choice_row.busy
        running: visible
        width: 22
        height: 22
        padding: 0
        Accessible.ignored: true
      }

      Rectangle
      {
        anchors.centerIn: parent
        visible: choice_row.checked
        width: 11
        height: 11
        radius: 6
        color: theme.accentColor
      }
    }

    ColumnLayout
    {
      Layout.fillWidth: true
      spacing: 3

      // The tag beside the title while the two fit on one line, else under it: a title of one long word has nowhere to
      // break, and beside the tag it would be drawn over it.
      GridLayout
      {
        id: title_grid
        Layout.fillWidth: true
        columns: title_label.implicitWidth + columnSpacing + default_tag.implicitWidth <= room ? 3 : 1
        columnSpacing: 6
        rowSpacing: 0

        /** What the ring and the administrator's mark leave of the row. */
        readonly property real room: content_row.width - 22 - 14 - ( choice_row.lockedByAdministrator ? administrator_mark.size + 14 : 0 )

        PlainLabel
        {
          id: title_label
          objectName: "choiceRowTitle"
          text: choice_row.title
          Accessible.ignored: true // the row's name
          horizontalAlignment: Text.AlignLeft // leading edge: mirrored right-to-left, whatever the text's own script
          font.weight: choice_row.checked ? Font.DemiBold : Font.Medium
          color: choice_row.lockedByAdministrator ? theme.textDisabledColor : theme.textPrimaryColor
          wrapMode: Text.WordWrap
          Layout.maximumWidth: Math.max( 40, title_grid.room )
        }

        Label
        {
          id: default_tag
          objectName: "choiceRowDefaultTag"
          textFormat: Text.PlainText
          visible: choice_row.isDefault
          text: qsTr( "(default)" ) // fits: beside the title only where both do, else on a line of its own
          font.pointSize: theme.fontSizeCaption
          font.weight: Font.DemiBold
          color: theme.textSecondaryColor
        }

        Item { Layout.fillWidth: true; visible: title_grid.columns > 1 }
      }

      PlainLabel
      {
        Layout.fillWidth: true
        visible: text.length > 0
        text: choice_row.description
        Accessible.ignored: true // the row's description
        horizontalAlignment: Text.AlignLeft
        wrapMode: Text.WordWrap
        font.pointSize: theme.fontSizeCaption
        color: choice_row.lockedByAdministrator ? theme.textDisabledColor : theme.textSecondaryColor
      }
    }

    AdministratorMark
    {
      id: administrator_mark
      visible: choice_row.lockedByAdministrator
      Layout.alignment: Qt.AlignVCenter
      hovered: administrator_catcher.containsMouse
    }
  }

  Rectangle
  {
    visible: choice_row.showDivider
    height: 1
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.bottom: parent.bottom
    anchors.leftMargin: 14 + 22 + 14
    color: theme.dividerColor
  }

  // The keyboard's focus (a tap never gives it), as on the settings rows.
  Rectangle
  {
    objectName: "focusRing"
    visible: choice_row.visualFocus
    anchors.fill: parent
    anchors.margins: 2
    radius: 4
    color: "transparent"
    border.width: 2
    border.color: theme.accentColor
  }
}
