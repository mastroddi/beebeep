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
import "../components/KeepMessagesText.js" as KeepMessagesText

// Pushed by ConversationScreen.qml's header with a groupId property, for
// a CustomGroup (never the Default chat -- that header is inert). The
// group's identity block on top (avatar with a camera badge for an admin,
// name, member count), then, for an admin, the editable name/color card
// (chatListModel.updateGroupIdentity()/updateGroupAvatar() -- Core itself
// already refuses a non-admin's call, this is just not showing controls
// with nothing they could actually do), then the administrators and the
// members as cards of MemberRows with the "Edit administrators"/"Invite"
// actions as rows of those same cards, the pending invitations for an
// admin (AddGroupMemberScreen.qml calls chatListModel.inviteToGroup() --
// a page, not a Dialog, since a scrollable list to choose from is real
// content), and "Leave group" alone at the bottom, in dangerColor. A
// member out of our circles says "Not visible to you" on its row; under
// the members, the admin reads which members share none of its circles.
Item
{
  id: group_detail_screen
  objectName: "groupDetailScreen"

  property var groupId: 0
  property var fields: ( {} )
  property string selectedColorHex: ""
  /** "members" or "rules": that card scrolled into view, as a swipe brings it -- the console's gui_show, for the screenshots. */
  property string scrolledTo
  onScrolledToChanged: if( scrolledTo === "members" || scrolledTo === "rules" ) scroll_timer.start()

  // Set as the page is pushed, before its first layout: applied once it has slid in.
  Timer
  {
    id: scroll_timer
    interval: 300
    onTriggered:
    {
      const card = group_detail_screen.scrolledTo === "rules" ? group_rules_section : members_section
      detail_flickable.contentY = Math.max( 0, Math.min( content_column.y + card.y - 12, detail_flickable.contentHeight - detail_flickable.height ) )
    }
  }

  /** Moves when a rule of "Auto-delete messages" changes: the row asks its own again. */
  property int keepMessagesRevision: 0

  Connections
  {
    target: keepMessagesController
    function onRulesChanged() { ++group_detail_screen.keepMessagesRevision }
  }

  readonly property var memberIds: group_detail_screen.fields.memberIds || []
  readonly property var adminIds: group_detail_screen.fields.adminIds || []
  readonly property bool isLocalUserAdmin: group_detail_screen.fields.isLocalUserAdmin === true
  readonly property var pendingInvitations: group_detail_screen.fields.pendingInvitations || []
  // Asked of Core at each refresh(): groupMembersOutOfSightAnswered() brings them.
  property var membersOutOfSight: []
  // The rows read userListModel.userAsMap() for their member; a Repeater
  // keeps them while the member ids stay equal, so this is what makes them
  // read again when a member or our circles change.
  property int membersRevision: 0

  // The members sharing none of our circles, for the admin: at most three
  // pairs by name, the rest counted -- a large group can have thousands.
  function membersOutOfSightText()
  {
    const pairs = group_detail_screen.membersOutOfSight
    if( pairs.length === 0 )
      return ""
    group_detail_screen.membersRevision
    const name_of = function( id ) { return userListModel.userAsMap( id ).displayName || "" }
    const shown = pairs.slice( 0, 3 ).map( pair => qsTr( "%1 and %2" ).arg( name_of( pair[ 0 ] ) ).arg( name_of( pair[ 1 ] ) ) )
    const listed = pairs.length > shown.length
      //: A pair is two members who do not see each other; %1 is a list like 'Alessandra and Luca'.
      ? qsTr( "%1, and %n more pair(s)", "", pairs.length - shown.length ).arg( shown.join( ", " ) )
      : shown.join( ", " )
    return qsTr( "Some members share none of your circles: %1. They may not see each other, and each receives the group's messages only from the members they see." ).arg( listed )
  }

  function refresh()
  {
    group_detail_screen.fields = chatListModel.groupAsMap( group_detail_screen.groupId )
    chatListModel.requestGroupMembersOutOfSight( group_detail_screen.groupId )
  }

  // Deliberately separate from refresh(): the editable fields below are
  // seeded from fields once, not continuously re-bound, the same
  // "don't fight the admin's own in-progress typing" reasoning
  // HomeScreen.qml's own loadFromController() comment already explains --
  // refresh() itself still runs on every chatListModel change (so the
  // member list and read-only header stay live), just without touching
  // these two.
  function loadEditableFieldsFromController()
  {
    group_name_row.text = group_detail_screen.fields.name || ""
    group_detail_screen.selectedColorHex = group_detail_screen.fields.colorHex || ""
  }

  Component.onCompleted:
  {
    group_detail_screen.refresh()
    group_detail_screen.loadEditableFieldsFromController()
  }

  Connections
  {
    target: chatListModel
    function onDataChanged() { group_detail_screen.refresh() }
    function onModelReset() { group_detail_screen.refresh() }
    // An answer for another group's screen is not this one's.
    function onGroupMembersOutOfSightAnswered( group_id, pairs )
    {
      if( group_id === group_detail_screen.groupId )
        group_detail_screen.membersOutOfSight = pairs
    }
  }

  // Who sees whom follows our circles too.
  Connections
  {
    target: circlesController
    function onCirclesChanged()
    {
      group_detail_screen.refresh()
      group_detail_screen.membersRevision++
    }
  }

  Connections
  {
    target: userListModel
    function onDataChanged() { group_detail_screen.membersRevision++ }
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: group_detail_screen.fields.name || ""
      subtitle: qsTr( "%n member(s)", "", group_detail_screen.memberIds.length )
      onBackRequested: group_detail_screen.StackView.view.back()
    }

    Flickable
    {
      id: detail_flickable
      Layout.fillWidth: true
      Layout.fillHeight: true
      contentWidth: width
      contentHeight: content_column.implicitHeight + 40
      clip: true

      ColumnLayout
      {
        id: content_column
        // At most its stack's readable width, centred: cards do not stretch across a wide window.
        width: Math.min( parent.width - 32, group_detail_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 20
        spacing: 18

        Item
        {
          Layout.alignment: Qt.AlignHCenter
          Layout.preferredWidth: theme.avatarProfileSize
          Layout.preferredHeight: theme.avatarProfileSize

          AvatarImage
          {
            anchors.fill: parent
            userId: group_detail_screen.groupId
            avatarVersion: group_detail_screen.fields.avatarVersion || 0
            displayName: group_detail_screen.fields.name || ""
            colorHex: group_detail_screen.selectedColorHex
          }

          // Admin-only: the picture changes right away (Core::updateGroupAvatar()),
          // unlike name/color which are staged into the Save button below.
          Rectangle
          {
            visible: group_detail_screen.isLocalUserAdmin
            width: 36
            height: 36
            radius: 18
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.rightMargin: -2
            anchors.bottomMargin: -2
            color: theme.accentColor
            border.width: 3
            border.color: theme.backgroundColor

            Icon
            {
              anchors.centerIn: parent
              name: "camera"
              size: 18
              color: theme.textOnAccentColor
            }

            MouseArea
            {
              anchors.fill: parent
              cursorShape: Qt.PointingHandCursor
              onClicked: group_avatar_photo_chooser.open()
            }
          }
        }

        PlainLabel
        {
          Layout.alignment: Qt.AlignHCenter
          Layout.topMargin: -6
          text: group_detail_screen.fields.name || ""
          font.bold: true
          font.pointSize: theme.fontSizeBody + 6
          color: theme.textPrimaryColor
        }

        // The group's history from BeeBEEP 5.x, when there is one.
        ArchiveCard
        {
          Layout.fillWidth: true
          archive: { chatArchiveListModel.revision; return chatArchiveListModel.archiveForChat( group_detail_screen.groupId ) }
          onClicked: group_detail_screen.StackView.view.push( Qt.resolvedUrl( "ArchiveViewerScreen.qml" ), { archiveId: archive.archiveId } )
        }

        // Admin-only: Core::updateGroupIdentity() already refuses a
        // non-admin's call -- these controls just aren't shown to someone
        // who couldn't use them.
        SettingsSection
        {
          Layout.fillWidth: true
          title: qsTr( "Group settings" )
          visible: group_detail_screen.isLocalUserAdmin

          FieldRow
          {
            id: group_name_row
            field.onAccepted: if( save_button.enabled ) save_button.clicked() // Enter saves, as Save
            label: qsTr( "Name" )
            errorText: appController.nameProblem( text )
          }

          SettingsRow
          {
            title: qsTr( "Color" )
            subtitle: qsTr( "Tap to change" )
            navigates: true
            onClicked: group_detail_screen.StackView.view.push(
              Qt.resolvedUrl( "ColorSelectorScreen.qml" ),
              {
                currentColorHex: group_detail_screen.selectedColorHex,
                onColorPicked: function( hex ) { group_detail_screen.selectedColorHex = hex; }
              } )

            trailing: Rectangle
            {
              width: 28
              height: 28
              radius: 14
              color: group_detail_screen.selectedColorHex
              border.width: 1
              border.color: theme.colorSwatchBorderColor
            }
          }

          Item
          {
            Layout.fillWidth: true
            implicitHeight: save_button.implicitHeight + 24

            ActionButton
            {
              id: save_button
              objectName: "groupSaveButton"
              anchors.centerIn: parent
              width: Math.min( parent.width, 320 )
              wide: true
              kind: "filled"
              text: qsTr( "Save" )
              enabled: group_name_row.errorText.length === 0
              onClicked: chatListModel.updateGroupIdentity(
                group_detail_screen.groupId, group_name_row.text, group_detail_screen.selectedColorHex )
            }
          }
        }

        SettingsSection
        {
          Layout.fillWidth: true
          title: qsTr( "Administrators (%1)" ).arg( group_detail_screen.adminIds.length )

          Repeater
          {
            // Filtered to the intersection with memberIds -- an adminId that
            // somehow outlived its own membership (shouldn't happen, but
            // this list is display-only, not the source of truth) is simply
            // not shown rather than rendered with no real member behind it.
            model: group_detail_screen.adminIds.filter(
              function( id ) { return group_detail_screen.memberIds.indexOf( id ) !== -1 } )

            delegate: MemberRow
            {
              readonly property var memberFields: { group_detail_screen.membersRevision; return userListModel.userAsMap( modelData ) }
              readonly property bool isSelf: modelData === appController.localUserId

              userId: modelData
              avatarVersion: memberFields.avatarVersion || 0
              displayName: isSelf ? qsTr( "You" ) : ( memberFields.displayName || "" )
              avatarDisplayName: memberFields.displayName || ""
              colorHex: memberFields.colorHex || ""
              desaturated: !!memberFields.outOfSight
              subtitle: memberFields.outOfSight ? qsTr( "Not visible to you" ) : ""
              // Where each one is now, as in Users; "You" reads our own status, as Telegram shows.
              showsPresence: true
              online: isSelf || !!memberFields.isOnline
              notResponding: !isSelf && !!memberFields.notResponding
              presence: isSelf ? appController.ownPresence : ( memberFields.presence || "" )
              overBluetooth: !isSelf && !!memberFields.overBluetooth
              relayName: isSelf ? "" : ( memberFields.relayName || "" )
              nearby: !isSelf && !!memberFields.nearby
              lastConnection: memberFields.lastConnection
              showsMark: isSelf || !!memberFields.isEffectiveContact
              isLegacy: !!memberFields.isLegacy
              legacyVersion: memberFields.legacyVersion || ""
              legacyPreNative: !!memberFields.legacyPreNative
              legacyTooOld: !!memberFields.legacyTooOld

              trailing: IconButton
              {
                visible: group_detail_screen.isLocalUserAdmin && !isSelf
                name: "close"
                color: theme.textSecondaryColor
                text: qsTr( "Remove from group" )
                onClicked: chatListModel.removeUserFromGroup( group_detail_screen.groupId, modelData )
              }
            }
          }

          // Shown only while the group genuinely has no admin at all (its
          // sole admin left without anyone else ever being promoted) --
          // otherwise every admin-gated action here would be permanently
          // unreachable. Any current member may claim it; whoever's own
          // claim is accepted first blocks everyone else's, since the group
          // then has a real admin again -- see Core::claimGroupAdmin()'s
          // own doc comment.
          SettingsRow
          {
            visible: group_detail_screen.adminIds.length === 0
            iconName: "alert"
            title: qsTr( "This group currently has no admin. Anyone can claim it." )
            //: 'It' is the administrator role of the group.
            subtitle: qsTr( "Tap to claim it" )
            navigates: true
            onClicked: chatListModel.claimGroupAdmin( group_detail_screen.groupId )
          }

          // Reachable whenever the local user could actually use it: already
          // an admin (promote/demote anyone), or the group has no admin at
          // all yet (the claim row above only ever self-promotes; this
          // offers the real multi-select flow instead).
          SettingsRow
          {
            visible: group_detail_screen.isLocalUserAdmin || group_detail_screen.adminIds.length === 0
            iconName: "shield"
            title: qsTr( "Edit administrators" )
            navigates: true
            onClicked: group_detail_screen.StackView.view.push(
              Qt.resolvedUrl( "GroupAdminsEditScreen.qml" ),
              { groupId: group_detail_screen.groupId } )
          }
        }

        SettingsSection
        {
          id: members_section
          Layout.fillWidth: true
          title: qsTr( "Members (%1)" ).arg( group_detail_screen.memberIds.length )

          Repeater
          {
            model: group_detail_screen.memberIds

            delegate: MemberRow
            {
              readonly property var memberFields: { group_detail_screen.membersRevision; return userListModel.userAsMap( modelData ) }
              readonly property bool isSelf: modelData === appController.localUserId

              objectName: "memberRow"
              userId: modelData
              avatarVersion: memberFields.avatarVersion || 0
              displayName: isSelf ? qsTr( "You" ) : ( memberFields.displayName || "" )
              avatarDisplayName: memberFields.displayName || ""
              colorHex: memberFields.colorHex || ""
              // Out of our circles: in the group, but nothing goes to it from
              // us, nor comes from it. Said in words, the avatar greyed too.
              desaturated: !!memberFields.outOfSight
              subtitle: memberFields.outOfSight ? qsTr( "Not visible to you" ) : ""
              isAdmin: group_detail_screen.adminIds.indexOf( modelData ) !== -1
              // Where each one is now, as in Users; "You" reads our own status, as Telegram shows.
              showsPresence: true
              online: isSelf || !!memberFields.isOnline
              notResponding: !isSelf && !!memberFields.notResponding
              presence: isSelf ? appController.ownPresence : ( memberFields.presence || "" )
              overBluetooth: !isSelf && !!memberFields.overBluetooth
              relayName: isSelf ? "" : ( memberFields.relayName || "" )
              nearby: !isSelf && !!memberFields.nearby
              lastConnection: memberFields.lastConnection
              showsMark: isSelf || !!memberFields.isEffectiveContact
              isLegacy: !!memberFields.isLegacy
              legacyVersion: memberFields.legacyVersion || ""
              legacyPreNative: !!memberFields.legacyPreNative
              legacyTooOld: !!memberFields.legacyTooOld

              trailing: IconButton
              {
                visible: group_detail_screen.isLocalUserAdmin && !isSelf
                name: "close"
                color: theme.textSecondaryColor
                text: qsTr( "Remove from group" )
                onClicked: chatListModel.removeUserFromGroup( group_detail_screen.groupId, modelData )
              }
            }
          }

          // One action, "Invite": a Contact joins by accepting; a 5.x peer,
          // which cannot accept, is added -- Core's per-peer decision, not
          // a second button.
          SettingsRow
          {
            visible: group_detail_screen.isLocalUserAdmin
            iconName: "person-add"
            //: A button: the verb.
            title: qsTr( "Invite" )
            navigates: true
            onClicked: group_detail_screen.StackView.view.push(
              Qt.resolvedUrl( "AddGroupMemberScreen.qml" ),
              { groupId: group_detail_screen.groupId } )
          }
        }

        // For the admin: the pairs sharing none of its circles, which a change
        // of circles made (an addition sharing none is refused), so it decides.
        // **A warning, never colour alone**: the amber glyph says "look", the
        // words say what; warningTextColor, whose light value an icon can
        // carry on the page (warningColor's is under 3:1 there).
        RowLayout
        {
          objectName: "membersOutOfSightRow"
          visible: group_detail_screen.isLocalUserAdmin && group_detail_screen.membersOutOfSight.length > 0
          Layout.fillWidth: true
          Layout.topMargin: -10 // under its card, closer than the next card
          Layout.leftMargin: 14
          Layout.rightMargin: 14
          spacing: 8

          Icon
          {
            objectName: "membersOutOfSightIcon"
            Layout.alignment: Qt.AlignTop
            name: "alert"
            size: 18
            color: theme.warningTextColor
            Accessible.role: Accessible.Graphic
            //: Read by a screen reader for the warning sign before a note.
            Accessible.name: qsTr( "Warning" )
          }

          PlainLabel
          {
            objectName: "membersOutOfSightNote"
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            font.pointSize: theme.fontSizeCaption
            color: theme.textSecondaryColor
            text: group_detail_screen.membersOutOfSightText()
          }
        }

        // The group's own rules, as every member holds them: an admin
        // changes them here, at once; anyone else reads what is on.
        GroupRulesCard
        {
          id: group_rules_section
          objectName: "groupRulesCard"
          Layout.fillWidth: true
          editable: group_detail_screen.isLocalUserAdmin
          addMode: group_detail_screen.fields.rulesAddMode || "off"
          removeAfterDays: group_detail_screen.fields.rulesRemoveAfterDays || 0
          setByName: group_detail_screen.fields.rulesSetByName || ""
          setByLocalUser: group_detail_screen.fields.rulesSetById === appController.localUserId
          setByAdmin: group_detail_screen.fields.rulesSetByAdmin || false
          onRulesEdited: function( add_mode, remove_after_days ) { chatListModel.setGroupRules( group_detail_screen.groupId, add_mode, remove_after_days ) }
        }

        // For an admin who did not set the rules: who did, and that a
        // change makes them theirs -- under the card, as the note above.
        PlainLabel
        {
          objectName: "groupRulesSetByNote"
          visible: text !== ""
          Layout.fillWidth: true
          Layout.topMargin: -10 // under its card, closer than the next card
          Layout.leftMargin: 14
          Layout.rightMargin: 14
          wrapMode: Text.WordWrap
          font.pointSize: theme.fontSizeCaption
          color: theme.textSecondaryColor
          text: group_rules_section.otherAdminNote
        }

        // The invitations still waiting for an answer -- the inviter's own
        // list, local, never on the wire; withdrawing sends nothing (a
        // late acceptance is answered "no longer valid").
        SettingsSection
        {
          Layout.fillWidth: true
          visible: group_detail_screen.isLocalUserAdmin && group_detail_screen.pendingInvitations.length > 0
          title: qsTr( "Pending invitations (%1)" ).arg( group_detail_screen.pendingInvitations.length )

          Repeater
          {
            model: group_detail_screen.pendingInvitations

            delegate: MemberRow
            {
              readonly property var inviteeFields: userListModel.userAsMap( modelData.inviteeId )

              userId: modelData.inviteeId
              avatarVersion: inviteeFields.avatarVersion || 0
              displayName: modelData.inviteeName || ""
              colorHex: inviteeFields.colorHex || ""
              subtitle: qsTr( "Waiting for an answer" )

              trailing: ActionButton
              {
                objectName: "withdrawInvitationButton"
                //: A button that takes back an invitation.
                text: qsTr( "Withdraw" )
                onClicked: chatListModel.withdrawGroupInvitation( group_detail_screen.groupId, modelData.invitationId )
              }
            }
          }
        }

        // How long this chat's messages stay on this device, as in the
        // settings or by a choice of its own.
        SettingsSection
        {
          Layout.fillWidth: true

          SettingsRow
          {
            readonly property string choice: { group_detail_screen.keepMessagesRevision; return keepMessagesController.choiceOf( group_detail_screen.groupId ) }
            objectName: "keepMessagesRow"
            iconName: "clock"
            lockedByAdministrator: keepMessagesController.locked
            title: qsTr( "Auto-delete messages" )
            value: choice === "AsInSettings" ? KeepMessagesText.asInSettings( keepMessagesController.rule ) : KeepMessagesText.choiceName( choice )
            navigates: !keepMessagesController.locked
            onClicked: group_detail_screen.StackView.view.push( Qt.resolvedUrl( "KeepMessagesScreen.qml" ), { chatId: group_detail_screen.groupId } )
          }
        }

        // Deliberately last on the screen, in its own card -- a leave/exit
        // action reads as destructive next to routine member-management
        // ("Add member") or admin-only editing above it, so it doesn't sit
        // shoulder-to-shoulder with either.
        SettingsSection
        {
          Layout.fillWidth: true

          // The group's messages go from this device; the group, its
          // members and the membership stay. Asks first.
          SettingsRow
          {
            objectName: "deleteConversationRow"
            iconName: "trash"
            title: qsTr( "Delete conversation" )
            destructive: true
            navigates: true
            onClicked: delete_conversation_dialog.open()
          }

          SettingsRow
          {
            iconName: "close"
            title: qsTr( "Leave group" )
            destructive: true
            navigates: true
            onClicked: leave_group_dialog.open()
          }
        }
      }
    }
  }

  AvatarPhotoChooser
  {
    id: group_avatar_photo_chooser
    onChosen: function( png_bytes ) { chatListModel.updateGroupAvatar( group_detail_screen.groupId, png_bytes ) }
  }

  DeleteConversationDialog
  {
    id: delete_conversation_dialog
    objectName: "deleteConversationDialog"
    anchors.centerIn: parent
    width: Math.min( group_detail_screen.width * 0.9, 320 )
    // Back to the chat, so the person sees it emptied: only its header opens this screen.
    onDeleteConfirmed:
    {
      appController.clearChat( group_detail_screen.groupId )
      group_detail_screen.StackView.view.back()
    }
  }

  ConfirmDialog
  {
    id: leave_group_dialog
    anchors.centerIn: parent
    width: Math.min( group_detail_screen.width * 0.9, 320 )
    heading: qsTr( "Leave group" )
    actions: ConfirmAction
    {
      text: qsTr( "Leave group" )
      accessibleName: qsTr( "Leave the group %1" ).arg( group_detail_screen.fields.name || "" )
      destructive: true
      onTriggered:
      {
        chatListModel.leaveGroup( group_detail_screen.groupId )
        group_detail_screen.StackView.view.back()
      }
    }
    modal: true

    PlainLabel
    {
      // availableWidth, not parent.width -- avoids QQC2 Dialog's own
      // known implicitHeight binding loop, see MessageBubble.qml's own
      // delete_message_dialog comment.
      width: leave_group_dialog.availableWidth
      wrapMode: Text.WordWrap
      text: qsTr( "Leave \"%1\"? You'll need a new invitation from an admin to rejoin." ).arg( group_detail_screen.fields.name || "" )
    }
  }
}
