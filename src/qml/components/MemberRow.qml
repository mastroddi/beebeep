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

// One person in a list that isn't the Users tab itself: a group's
// members/admins (GroupDetailScreen.qml), the pick-a-member pages
// (AddGroupMemberScreen.qml, GroupAdminsEditScreen.qml). Avatar, name,
// optional subtitle, and a trailing slot for whatever the list needs (a
// remove button, a CheckBox). Whole-row tap when clickable. In a
// ListView delegate set width to the view's; inside a SettingsSection it
// fills the card. The bottom divider is managed by the enclosing
// SettingsSection (or left on, in a ListView).
Item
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
  /** Inside a control that names the person itself (its Accessible.name and description): the avatar and the labels stay silent, so nothing is said twice. */
  property bool accessibleSilent: false
  /** Managed by SettingsSection -- off on the card's last visible row. */
  property bool showDivider: true
  property bool dividerHooked: false
  property alias trailing: trailing_slot.data

  signal clicked()

  Layout.fillWidth: true
  implicitHeight: Math.max( 56, content_row.implicitHeight + 16 )

  Rectangle
  {
    anchors.fill: parent
    color: member_row.clickable && press_area.pressed ? theme.accentSoftColor : "transparent"
  }

  MouseArea
  {
    id: press_area
    anchors.fill: parent
    enabled: member_row.clickable
    onClicked: member_row.clicked()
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

    AvatarImage
    {
      Layout.preferredWidth: theme.avatarHeaderSize
      Layout.preferredHeight: theme.avatarHeaderSize
      userId: member_row.userId
      avatarVersion: member_row.avatarVersion
      displayName: member_row.avatarDisplayName
      colorHex: member_row.colorHex
      desaturated: member_row.desaturated
      Accessible.ignored: member_row.accessibleSilent
    }

    ColumnLayout
    {
      Layout.fillWidth: true
      spacing: 1

      PlainLabel
      {
        horizontalAlignment: Text.AlignLeft
        Layout.fillWidth: true
        text: member_row.displayName
        elide: Text.ElideRight
        font.weight: Font.DemiBold
        color: theme.textPrimaryColor
        Accessible.ignored: member_row.accessibleSilent
      }

      PlainLabel
      {
        horizontalAlignment: Text.AlignLeft
        Layout.fillWidth: true
        visible: text.length > 0
        text: member_row.subtitle
        elide: Text.ElideRight
        font.pointSize: theme.fontSizeCaption
        color: theme.textSecondaryColor
        Accessible.ignored: member_row.accessibleSilent
      }
    }

    Row
    {
      id: trailing_slot
      spacing: 0
    }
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
