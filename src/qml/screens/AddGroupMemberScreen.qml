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
import "../components/ListKeyboard.js" as ListKeyboard

// Pushed by GroupDetailScreen.qml's own "Invite" row, with a groupId
// property: an optional message for the invitation on top, then the peers
// that may be brought in, as MemberRows (groupCandidateModel): one's own
// Contacts and 5.x peers (Core::isAddableToGroup()) first, then every peer
// met directly (Core::isInvitableAsNewContact()), whose row says "Becomes
// your contact" -- the consequence seen before the tap. Two pills, "All"
// and "Contacts", the Users screen's; hidden while nobody is listed
// beyond the Contacts, where two filters of one list would mean nothing.
// Tapping one invites it (chatListModel.inviteToGroup(): a peer met
// directly is made a Contact first, a Contact gets an invitation in the
// private chat and joins by accepting, a 5.x peer, which cannot accept,
// is added) and pops back. A member already, or one invited and not
// answered yet, stays listed, dimmed, so the list reads as "everyone I
// could bring in"; so does a Contact out of our circles, "Not visible to
// you": the invitation would wait, unread, until the two saw each other
// again. A page, not a Dialog: a scrollable list to choose from
// is real content, not a yes/no confirmation.
//
// **The admin role lost while the page is open is seen, not refused**:
// fields.isLocalUserAdmin is read again on every change of the group, and
// without it no row can be picked and a note on top says why. Core's
// refusal under the field stays, for the race no screen can see.
Item
{
  id: add_group_member_screen

  property var groupId: 0
  property var fields: ( {} )
  /** Only an admin invites: the rows are picked only while it holds. */
  readonly property bool isLocalUserAdmin: add_group_member_screen.fields.isLocalUserAdmin === true

  /** The user whose invitation waits for Core's answer, one turn; 0 for none. */
  property var invitingUserId: 0

  /** Who our circles refuse here, by whom: the person's id as a string to the blocking member's name, "" when it shares none with us. */
  property var sightBlockers: ( {} )

  function refresh()
  {
    add_group_member_screen.fields = chatListModel.groupAsMap( add_group_member_screen.groupId )
    chatListModel.requestGroupSightBlockers( add_group_member_screen.groupId )
  }

  Connections
  {
    target: chatListModel
    function onGroupSightBlockersAnswered( group_id, blockers )
    {
      if( group_id === add_group_member_screen.groupId )
        add_group_member_screen.sightBlockers = blockers
    }
  }

  // The answer to this screen's own invitation: back on success, the
  // sentence under the field on a refusal. Another's is not ours.
  Connections
  {
    target: chatListModel
    enabled: add_group_member_screen.invitingUserId !== 0
    function onGroupInvitationAnswered( group_id, user_id, refusal_text )
    {
      if( group_id !== add_group_member_screen.groupId || user_id !== add_group_member_screen.invitingUserId )
        return
      add_group_member_screen.invitingUserId = 0
      if( refusal_text === "" )
        add_group_member_screen.StackView.view.back()
      else
        invitation_text_row.errorText = refusal_text
    }
  }

  // Who is out of our sight is userListModel.userAsMap()'s, read again
  // when a user or our circles change.
  property int sightRevision: 0
  // How many rows are listed beyond the Contacts, read again as rows come and go.
  property int candidatesRevision: 0
  readonly property int newContactCount: { add_group_member_screen.candidatesRevision; return groupCandidateModel.countOf( "isInvitableAsNewContact", true ) }

  Component.onCompleted:
  {
    groupCandidateModel.requiredRoleName = "isGroupCandidate" // one proxy for every opening: "All" again
    add_group_member_screen.refresh()
  }

  Connections
  {
    target: groupCandidateModel
    function onRowsInserted() { add_group_member_screen.candidatesRevision++ }
    function onRowsRemoved() { add_group_member_screen.candidatesRevision++ }
    function onModelReset() { add_group_member_screen.candidatesRevision++ }
    function onDataChanged() { add_group_member_screen.candidatesRevision++ }
  }

  Connections
  {
    target: userListModel
    function onDataChanged()
    {
      add_group_member_screen.sightRevision++
      chatListModel.requestGroupSightBlockers( add_group_member_screen.groupId ) // someone's circles may have changed
    }
  }

  Connections
  {
    target: circlesController
    function onCirclesChanged()
    {
      add_group_member_screen.sightRevision++
      chatListModel.requestGroupSightBlockers( add_group_member_screen.groupId )
    }
  }

  Connections
  {
    target: chatListModel
    function onDataChanged() { add_group_member_screen.refresh() }
    function onModelReset() { add_group_member_screen.refresh() }
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      //: A button: the verb.
      title: qsTr( "Invite" )
      subtitle: add_group_member_screen.fields.name || ""
      onBackRequested: add_group_member_screen.StackView.view.back()
    }

    // The role lost while the page is open: said once, on top, instead of a refusal at each tap.
    NoticeBar
    {
      objectName: "notAdminNote"
      Layout.fillWidth: true
      Layout.maximumWidth: add_group_member_screen.StackView.view?.readableWidth ?? Number.POSITIVE_INFINITY
      Layout.alignment: Qt.AlignHCenter
      Layout.leftMargin: 12
      Layout.rightMargin: 12
      Layout.topMargin: 12
      card: true
      warning: true
      visible: add_group_member_screen.fields.isLocalUserAdmin === false
      text: qsTr( "You are no longer an admin of this group: ask one of its admins to invite people." )
    }

    // The invitation's short text: what the invitee reads under "X
    // invites you to Y" -- the welcome a group of one cannot say in its
    // own chat yet.
    SettingsSection
    {
      Layout.fillWidth: true
      Layout.maximumWidth: add_group_member_screen.StackView.view?.readableWidth ?? Number.POSITIVE_INFINITY // centred, as every page's cards
      Layout.alignment: Qt.AlignHCenter
      Layout.margins: 12

      // enter: nothing: an optional note, the people chosen are the step and Invite its action
      FieldRow
      {
        id: invitation_text_row
        label: qsTr( "Message with the invitation (optional)" )

        Connections
        {
          target: invitation_text_row.field
          function onTextChanged() { invitation_text_row.errorText = "" }
        }
      }
    }

    // "All" (the default) and "Contacts": shown only when "All" lists more.
    FilterPills
    {
      id: candidate_pills
      objectName: "groupCandidatePills"
      Layout.maximumWidth: add_group_member_screen.StackView.view?.readableWidth ?? Number.POSITIVE_INFINITY
      Layout.alignment: Qt.AlignHCenter
      Layout.leftMargin: 12
      Layout.rightMargin: 12
      Layout.bottomMargin: 8
      visible: add_group_member_screen.newContactCount > 0 || currentIndex !== 0
      labels: [ qsTr( "All" ), qsTr( "Contacts" ) ]
      onCurrentIndexChanged: groupCandidateModel.requiredRoleName = [ "isGroupCandidate", "isAddableToGroup" ][ currentIndex ]
    }

    ListView
    {
      id: candidates_list_view
      objectName: "groupCandidateList"
      Layout.fillWidth: true
      Layout.maximumWidth: add_group_member_screen.StackView.view?.readableWidth ?? Number.POSITIVE_INFINITY // centred, as every page's cards
      Layout.alignment: Qt.AlignHCenter
      Layout.fillHeight: true
      clip: true
      model: groupCandidateModel
      // The row the arrows reach shows the keyboard's focus; the list moves by itself.
      Keys.onPressed: ( event ) => ListKeyboard.showRowReached( candidates_list_view, event )

      delegate: MemberRow
      {
        readonly property bool alreadyMember: ( add_group_member_screen.fields.memberIds || [] ).indexOf( model.userId ) !== -1
        readonly property bool alreadyInvited: ( add_group_member_screen.fields.pendingInvitations || [] ).some( function( invitation ) { return invitation.inviteeId === model.userId } )
        // Core decides who is listed and who becomes a Contact
        // (groupCandidateModel's roles), the screen only shows.
        readonly property bool becomesContact: model.isInvitableAsNewContact
        // Known out of sight by what it declared lately: nothing presumed of the others.
        readonly property bool outOfSight: { add_group_member_screen.sightRevision; return !!userListModel.userAsMap( model.userId ).outOfSight }
        // Refused by our circles: by a member it shares none of them with, or by ourselves ("" -- not visible to us).
        readonly property var sightBlocker: add_group_member_screen.sightBlockers[ String( model.userId ) ]
        readonly property bool refusedBySight: sightBlocker !== undefined

        objectName: "candidateRow"
        choosable: true
        width: ListView.view.width
        userId: model.userId
        avatarVersion: model.avatarVersion
        displayName: model.displayName
        colorHex: model.colorHex
        desaturated: !model.isOnline
        subtitle: alreadyMember ? qsTr( "Already a member" )
                  : alreadyInvited ? qsTr( "Invited: waiting for an answer" )
                  : ( outOfSight || sightBlocker === "" ) ? qsTr( "Not visible to you" )
                  //: Why a person cannot be invited: %1 is a member's name.
                  : refusedBySight ? qsTr( "Shares none of your circles with %1" ).arg( sightBlocker )
                  : becomesContact ? qsTr( "Becomes your contact" )
                  : ( model.isOnline ? ( model.isNotResponding ? qsTr( "Not responding" ) : qsTr( "Online" ) ) : "" )
        opacity: clickable ? 1 : 0.5
        clickable: add_group_member_screen.isLocalUserAdmin && !alreadyMember && !alreadyInvited && !outOfSight && !refusedBySight
        onClicked:
        {
          // Stays, with the text kept, when Core refuses (the text too
          // long, the admin role lost in a race the page could not see):
          // popping would lose both silently.
          // Never a maximumLength on the field: a paste cut short without
          // a word would go out as the invitation. The sentence says
          // why -- ChatListModel::inviteToGroup() words Core's reason,
          // one turn later (groupInvitationAnswered()).
          if( add_group_member_screen.invitingUserId !== 0 )
            return // one invitation at a time
          add_group_member_screen.invitingUserId = model.userId
          chatListModel.inviteToGroup( add_group_member_screen.groupId, model.userId, invitation_text_row.text )
        }
      }

      Label
      {
        textFormat: Text.PlainText
        anchors.centerIn: parent
        width: parent.width * 0.8
        visible: candidates_list_view.count === 0
        text: qsTr( "Nobody found yet: people appear here once found on the network." )
        color: theme.textSecondaryColor
        wrapMode: Text.WordWrap
        horizontalAlignment: Text.AlignHCenter
      }
    }
  }
}
