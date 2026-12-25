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
import "PresenceText.js" as PresenceText

// One person in a list that isn't the Users tab itself: a group's
// members/admins (GroupDetailScreen.qml), the pick-a-member pages
// (AddGroupMemberScreen.qml, GroupAdminsEditScreen.qml). Avatar, name,
// optional subtitle, and a trailing slot for whatever the list needs (a
// remove button, a CheckBox). Whole-row tap when clickable. In a
// ListView delegate set width to the view's; inside a SettingsSection it
// fills the card. The bottom divider is managed by the enclosing
// SettingsSection (or left on, in a ListView).
//
// With showsPresence -- a group's details -- the row reads as the Users
// tab does: the avatar's colour, Bluetooth badge and status mark
// (PresenceAvatar.qml), the line of where the person is now
// (PresenceLine.qml) in place of the subtitle, "Admin" after it, and "5.x"
// at the trailing side. A subtitle still wins over that line: a member out of
// our circles says so, greyed. Off by default: a page to pick people from
// shows names, not presence.
//
// With choosable -- a page to pick people from -- the row takes the
// keyboard's focus as the mouse's click: Space or Enter chooses it, the
// arrows move to the next one, and a screen reader hears one control, the
// name and the line under it. **Reached also where it cannot be chosen**,
// so that the reason written there is heard.
FocusScope
{
  id: member_row

  property int userId: 0
  property var avatarVersion: 0
  property string displayName
  /** The name the generated-initials avatar is drawn from -- the real one even when the row says "You". */
  property string avatarDisplayName: displayName
  property string colorHex
  property string subtitle
  property bool desaturated: false
  property bool clickable: false
  /** One of the people to pick from: see above. Off where the row's own control (a CheckBox) is what the keyboard uses. */
  property bool choosable: false
  /** Where several can be picked: a tick box to a screen reader, and whether it is ticked. */
  property bool tickable: false
  property bool ticked: false
  /** The button's own, for ListKeyboard.js and the list. */
  property alias focusReason: press_area.focusReason
  readonly property alias visualFocus: press_area.visualFocus
  readonly property bool labelsSilent: member_row.accessibleSilent || member_row.choosable
  /** Inside a control that names the person itself (its Accessible.name and description): the avatar and the labels stay silent, so nothing is said twice. */
  property bool accessibleSilent: false
  /** Managed by SettingsSection -- off on the card's last visible row. */
  property bool showDivider: true
  property bool dividerHooked: false
  property alias trailing: trailing_slot.data

  /** The presence's facts below are shown: the avatar's marks, the line in place of an empty subtitle, the tags. */
  property bool showsPresence: false
  property bool online: false
  property bool notResponding: false
  /** ShownPresence's key: "" for Available. */
  property string presence
  property bool overBluetooth: false
  property string relayName
  property bool nearby: false
  property var lastConnection
  /** False where the status does not count (not a contact): no mark on the avatar. */
  property bool showsMark: true
  /** An "Admin" tag, the last under the name. */
  property bool isAdmin: false
  /** A "5.x" tag at the trailing side. */
  property bool isLegacy: false
  property string legacyVersion
  property bool legacyPreNative: false
  property bool legacyTooOld: false

  /** As in the Users list: at the trailing side "5.x" would leave the name too little line, so it goes under it, last. */
  readonly property bool legacyUnder: content_row.width - theme.avatarHeaderSize - trailing_slot.implicitWidth - legacy_tag.implicitWidth - 3 * content_row.spacing < 6 * name_metrics.height

  FontMetrics
  {
    id: name_metrics
    font: name_label.font
  }

  signal clicked()

  Layout.fillWidth: true
  implicitHeight: Math.max( 56, content_row.implicitHeight + 16 )

  Rectangle
  {
    anchors.fill: parent
    color: member_row.clickable && press_area.pressed ? theme.accentSoftColor : "transparent"
  }

  AbstractButton
  {
    id: press_area
    objectName: "memberRowButton"
    anchors.fill: parent
    enabled: member_row.clickable || member_row.choosable
    focus: true
    focusPolicy: member_row.choosable ? Qt.StrongFocus : Qt.NoFocus
    hoverEnabled: false
    text: member_row.displayName
    checkable: member_row.tickable // its own state, the one Windows hears; the owner decides the choice, so a tap's own turn is undone
    checked: member_row.ticked
    onToggled: toggle()
    Accessible.ignored: !member_row.choosable
    Accessible.role: member_row.tickable ? Accessible.CheckBox : member_row.clickable ? Accessible.Button : Accessible.ListItem
    Accessible.name: member_row.displayName
    Accessible.description: member_row.subtitle
    Accessible.onPressAction: press_area.clicked()
    Keys.onReturnPressed: press_area.clicked()
    Keys.onEnterPressed: press_area.clicked()
    onClicked: if( member_row.clickable ) member_row.clicked()
  }

  RowLayout
  {
    id: content_row
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.verticalCenter: parent.verticalCenter
    anchors.leftMargin: 14
    anchors.rightMargin: 14
    spacing: 12

    PresenceAvatar
    {
      Layout.preferredWidth: theme.avatarHeaderSize
      Layout.preferredHeight: theme.avatarHeaderSize
      userId: member_row.userId
      avatarVersion: member_row.avatarVersion
      displayName: member_row.avatarDisplayName
      colorHex: member_row.colorHex
      online: member_row.showsPresence && member_row.online
      relayed: member_row.showsPresence && presence_line.relayedLine.length > 0
      nearby: member_row.showsPresence && presence_line.nearbyLine.length > 0
      overBluetooth: member_row.overBluetooth
      presence: member_row.showsPresence ? member_row.presence : ""
      showsMark: member_row.showsMark
      desaturated: member_row.desaturated || ( member_row.showsPresence && PresenceText.isGrey( online, relayed ) )
      accessibleSilent: member_row.labelsSilent
    }

    ColumnLayout
    {
      Layout.fillWidth: true
      spacing: 1

      // The name alone on its line, as in the Users list.
      PlainLabel
      {
        id: name_label
        objectName: "memberNameLabel"
        horizontalAlignment: Text.AlignLeft
        Layout.fillWidth: true
        text: member_row.displayName
        wrapMode: member_row.showsPresence ? Text.Wrap : Text.NoWrap
        maximumLineCount: member_row.showsPresence ? 2 : 1
        elide: Text.ElideRight
        font.weight: Font.DemiBold
        color: theme.textPrimaryColor
        Accessible.ignored: member_row.labelsSilent
      }

      // Under it, wrapping: where they are now or the subtitle, then "Admin".
      Flow
      {
        id: status_flow
        Layout.fillWidth: true
        visible: member_row.subtitle.length > 0 || ( member_row.showsPresence && ( presence_line.hasText || member_row.isAdmin || ( member_row.isLegacy && member_row.legacyUnder ) ) )
        spacing: 6

        PlainLabel
        {
          objectName: "memberSubtitleLabel"
          horizontalAlignment: Text.AlignLeft
          width: Math.min( Math.ceil( implicitWidth ), status_flow.width )
          visible: text.length > 0
          text: member_row.subtitle
          elide: Text.ElideRight
          font.pointSize: theme.fontSizeCaption
          color: theme.textSecondaryColor
          Accessible.ignored: member_row.labelsSilent
        }

        PresenceLine
        {
          id: presence_line
          width: Math.min( Math.ceil( implicitWidth ), status_flow.width )
          visible: member_row.showsPresence && member_row.subtitle.length === 0 && hasText
          online: member_row.online
          notResponding: member_row.notResponding
          presence: member_row.presence
          overBluetooth: member_row.overBluetooth
          relayName: member_row.relayName
          nearby: member_row.nearby
          lastConnection: member_row.lastConnection
        }

        RowTag
        {
          objectName: "adminTag"
          visible: member_row.showsPresence && member_row.isAdmin
          availableWidth: status_flow.width
          //: A tag under a member's name in a group's details: they administer the group.
          text: qsTr( "Admin" )
          accessibleSilent: member_row.labelsSilent
        }

        LegacyTag
        {
          objectName: "legacyTagUnder"
          visible: member_row.showsPresence && member_row.isLegacy && member_row.legacyUnder
          personName: member_row.avatarDisplayName
          version: member_row.legacyVersion
          preNative: member_row.legacyPreNative
          tooOld: member_row.legacyTooOld
        }
      }
    }

    // At the trailing side, before what the list puts there, as in the Users list.
    LegacyTag
    {
      id: legacy_tag
      objectName: "legacyTag"
      visible: member_row.showsPresence && member_row.isLegacy && !member_row.legacyUnder
      personName: member_row.avatarDisplayName
      version: member_row.legacyVersion
      preNative: member_row.legacyPreNative
      tooOld: member_row.legacyTooOld
    }

    Row
    {
      id: trailing_slot
      spacing: 0
    }
  }

  Rectangle
  {
    objectName: "focusRing"
    visible: member_row.visualFocus
    anchors.fill: parent
    anchors.margins: 2
    radius: 4
    color: "transparent"
    border.width: 2
    border.color: theme.accentColor
    Accessible.ignored: true
  }

  Rectangle
  {
    visible: member_row.showDivider
    height: 1
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.bottom: parent.bottom
    anchors.leftMargin: 14 + theme.avatarHeaderSize + 12
    color: theme.dividerColor
    Accessible.ignored: true
  }
}
