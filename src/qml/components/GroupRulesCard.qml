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

// A group's two rules, one card: invite contacts by itself (contacts
// online, or all of them) and remove members not seen for a number of
// days of use. CreateGroupScreen.qml keeps the values until the group
// exists; GroupDetailScreen.qml applies each change at once. **Every
// member holds them, signed by the admin who set them last**: every admin
// removes, but only that admin invites -- their own contacts. So
// `editable` false shows only what is on, in words, naming whose contacts
// are invited; and an admin who is not the one who set them reads, in
// `otherAdminNote`, that a change makes the rules theirs.
//
// The days are a digits-only field (1 to the top: a wrong value cannot be
// typed, a refused or empty one gives back the kept value), shown while
// the rule is on -- the pattern of Settings > Privacy's cleanup row.
SettingsSection
{
  id: group_rules_card

  /** "off", "contactsOnline" or "allContacts". */
  property string addMode: "off"
  /** Active days unseen before a member is removed; 0 never. */
  property int removeAfterDays: 0
  /** An admin's card: the switches; otherwise the rules said in words. */
  property bool editable: true
  /** The name of who set the rules last; empty when unsigned or unknown. */
  property string setByName: ""
  /** Whether the local user set them last. */
  property bool setByLocalUser: false
  /** Whether who set them is still an admin: only then are contacts invited. */
  property bool setByAdmin: false

  /** For an admin who did not set them: who did, and what a change does; empty otherwise. */
  readonly property string otherAdminNote:
  {
    if( !editable || setByLocalUser || ( addMode === "off" && removeAfterDays <= 0 ) )
      return ""
    if( addMode !== "off" && !setByAdmin )
      return qsTr( "No admin invites by these rules now: change them and they become yours, and your contacts are the ones invited." )
    if( setByName === "" )
      return ""
    //: 'Them' is the group's rules.
    return addMode !== "off" ? qsTr( "Set by %1. Change them and they become yours, and your contacts are the ones invited." ).arg( setByName )
                             //: 'Them' is the group's rules.
                             : qsTr( "Set by %1. Change them and they become yours." ).arg( setByName )
  }

  /** The person changed a rule: the new pair, for the page to keep or apply. */
  signal rulesEdited( string add_mode, int remove_after_days )

  readonly property int shownDays: removeAfterDays > 0 ? removeAfterDays : appController.groupMemberDays > 0 ? appController.groupMemberDays : appController.defaultGroupMemberDays

  title: qsTr( "Automatic members" )
  visible: editable || invitesShown || removeAfterDays > 0

  // Not an admin's card: the add rule is said only while someone applies it.
  readonly property bool invitesShown: !editable && addMode !== "off" && setByAdmin

  SettingsRow
  {
    visible: group_rules_card.editable
    iconName: "users"
    title: qsTr( "Add contacts to this group automatically" )
    subtitle: qsTr( "Each one is invited, and joins on accepting." )
    trailing: ToggleSwitch
    {
      objectName: "addAutomaticallySwitch"
      Accessible.name: qsTr( "Add contacts to this group automatically" ) // the row's title: the switch has no text of its own
      checked: group_rules_card.addMode !== "off"
      onToggled: group_rules_card.rulesEdited( checked ? "contactsOnline" : "off", group_rules_card.removeAfterDays )
    }
  }

  // The two choices, while the rule is on: rows of the card, drawn as every
  // choice in Settings is (ChoiceRow).
  ChoiceRow
  {
    objectName: "contactsOnlineChoice"
    visible: group_rules_card.editable && group_rules_card.addMode !== "off"
    title: qsTr( "Contacts online" )
    checked: group_rules_card.addMode === "contactsOnline"
    onClicked: group_rules_card.rulesEdited( "contactsOnline", group_rules_card.removeAfterDays )
  }

  ChoiceRow
  {
    objectName: "allContactsChoice"
    visible: group_rules_card.editable && group_rules_card.addMode !== "off"
    title: qsTr( "All your contacts" )
    checked: group_rules_card.addMode === "allContacts"
    onClicked: group_rules_card.rulesEdited( "allContacts", group_rules_card.removeAfterDays )
  }

  SettingsRow
  {
    id: remove_row
    visible: group_rules_card.editable
    iconName: "clock"
    title: qsTr( "Remove automatically members not seen for %n day(s)", "", group_rules_card.shownDays )
    subtitle: qsTr( "Counted in the days BeeBEEP was used on this device. Admins are never removed." )
    trailing: ToggleSwitch
    {
      objectName: "removeAutomaticallySwitch"
      Accessible.name: remove_row.title // the row's title: the switch has no text of its own
      checked: group_rules_card.removeAfterDays > 0
      onToggled: group_rules_card.rulesEdited( group_rules_card.addMode, checked ? group_rules_card.shownDays : 0 )
    }
  }

  Item
  {
    id: remove_days_row
    property bool dividerHooked: false
    property bool showDivider: true

    Layout.fillWidth: true
    visible: group_rules_card.editable && group_rules_card.removeAfterDays > 0
    implicitHeight: 10 + remove_days_layout.implicitHeight + 14

    RowLayout
    {
      id: remove_days_layout
      anchors.left: parent.left
      anchors.right: parent.right
      anchors.top: parent.top
      anchors.topMargin: 10 // clear of the divider over it
      anchors.leftMargin: 14 + 32 + 12
      anchors.rightMargin: 14
      spacing: 8

      Label
      {
        textFormat: Text.PlainText
        // Before the field, wrapping in what the field leaves of the row.
        Layout.maximumWidth: Math.max( 0, remove_days_layout.width - remove_days_layout.spacing - remove_days_field.width )
        text: qsTr( "Days of use:" )
        wrapMode: Text.Wrap
        color: theme.textSecondaryColor
        Accessible.ignored: true // the field's name says it
      }

      TextField
      {
        id: remove_days_field
        objectName: "removeDaysField"
        Layout.preferredWidth: 110
        text: group_rules_card.removeAfterDays
        inputMethodHints: Qt.ImhDigitsOnly | Qt.ImhNoFullscreen
        validator: IntValidator { bottom: 1; top: appController.maxInactiveUserDays }
        Accessible.name: qsTr( "Days of use before a member is removed" )
        Accessible.description: remove_row.subtitle
        onEditingFinished:
        {
          if( acceptableInput )
            group_rules_card.rulesEdited( group_rules_card.addMode, parseInt( text ) )
          else
            text = group_rules_card.removeAfterDays // never a value it would not keep
        }
      }

      Item { Layout.fillWidth: true }
    }

    Rectangle
    {
      visible: remove_days_row.showDivider
      height: 1
      anchors.left: parent.left
      anchors.right: parent.right
      anchors.bottom: parent.bottom
      anchors.leftMargin: 14 + 32 + 12
      color: theme.dividerColor
      Accessible.ignored: true
    }
  }

  // Not an admin's card: what is on, said.
  SettingsRow
  {
    objectName: "addRuleLine"
    visible: group_rules_card.invitesShown
    iconName: "users"
    title:
    {
      if( group_rules_card.setByName === "" )
        return group_rules_card.addMode === "allContacts" ? qsTr( "All the admin's contacts are invited" ) : qsTr( "The admin's contacts online are invited" )
      return group_rules_card.addMode === "allContacts" ? qsTr( "All of %1's contacts are invited" ).arg( group_rules_card.setByName )
                                                         : qsTr( "%1's contacts online are invited" ).arg( group_rules_card.setByName )
    }
  }

  SettingsRow
  {
    objectName: "removeRuleLine"
    visible: !group_rules_card.editable && group_rules_card.removeAfterDays > 0
    iconName: "clock"
    title: qsTr( "Members not seen for %n day(s) are removed", "", group_rules_card.removeAfterDays )
  }
}
