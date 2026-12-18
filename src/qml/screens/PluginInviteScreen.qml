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

// The participant picker of a plugin session: BeeBEEP's own, over
// pluginController.requestInvitableUsers() -- every remote user with
// SmartPluginInvitePolicy's verdict, the reason greyed under the ones
// that cannot be invited ("Does not have Chess", "Offline"), the hint
// under one whose capability is unknown ("May not have Chess", invitable
// all the same). One choice for a two-player mode, as many as the mode
// seats otherwise; Invite once the count is in range.
Item
{
  id: plugin_invite_screen

  property string pluginId: ""
  property string modeId: ""
  /** The chat's contact(s), ticked on arrival when invitable. */
  property var preselectedUserIds: []

  readonly property var pluginFields: pluginController.plugin( plugin_invite_screen.pluginId )
  readonly property var modeFields: ( plugin_invite_screen.pluginFields.modes || [] ).find( function( mode ) { return mode.id === plugin_invite_screen.modeId } ) || ( {} )
  readonly property int minOthers: Math.max( 1, ( plugin_invite_screen.modeFields.minPlayers || 2 ) - 1 )
  readonly property int maxOthers: Math.max( plugin_invite_screen.minOthers, ( plugin_invite_screen.modeFields.maxPlayers || 2 ) - 1 )
  readonly property bool singleChoice: plugin_invite_screen.maxOthers === 1

  property var candidates: []
  property var selectedUserIds: []
  /** The chat's contact(s) ticked once, with the first answer. */
  property bool preselected: false
  /** An invitation on its way: Invite waits for its outcome. */
  property bool inviting: false

  // The answer comes as pluginController's invitableUsersReady().
  function refresh()
  {
    pluginController.requestInvitableUsers( plugin_invite_screen.pluginId, plugin_invite_screen.modeId )
  }

  function takeCandidates( users )
  {
    plugin_invite_screen.candidates = users
    // A contact that stopped being invitable meanwhile leaves the selection.
    const invitable = plugin_invite_screen.candidates.filter( function( c ) { return c.invitable } ).map( function( c ) { return c.userId } )
    plugin_invite_screen.selectedUserIds = plugin_invite_screen.selectedUserIds.filter( function( id ) { return invitable.indexOf( id ) !== -1 } )
    if( plugin_invite_screen.preselected )
      return
    plugin_invite_screen.preselected = true
    for( const user_id of plugin_invite_screen.preselectedUserIds )
    {
      const candidate = plugin_invite_screen.candidates.find( function( c ) { return c.userId === user_id } )
      if( candidate && candidate.invitable && plugin_invite_screen.selectedUserIds.length < plugin_invite_screen.maxOthers )
        plugin_invite_screen.selectedUserIds = plugin_invite_screen.selectedUserIds.concat( [ user_id ] )
    }
  }

  function isSelected( user_id ) { return plugin_invite_screen.selectedUserIds.indexOf( user_id ) !== -1 }

  function toggle( user_id )
  {
    if( plugin_invite_screen.isSelected( user_id ) )
    {
      plugin_invite_screen.selectedUserIds = plugin_invite_screen.selectedUserIds.filter( function( id ) { return id !== user_id } )
      return
    }
    if( plugin_invite_screen.singleChoice )
      plugin_invite_screen.selectedUserIds = [ user_id ]
    else if( plugin_invite_screen.selectedUserIds.length < plugin_invite_screen.maxOthers )
      plugin_invite_screen.selectedUserIds = plugin_invite_screen.selectedUserIds.concat( [ user_id ] )
  }

  Component.onCompleted: plugin_invite_screen.refresh()

  Connections
  {
    target: userListModel
    function onDataChanged() { plugin_invite_screen.refresh() }
    function onModelReset() { plugin_invite_screen.refresh() }
    function onRowsInserted() { plugin_invite_screen.refresh() }
    function onRowsRemoved() { plugin_invite_screen.refresh() }
  }

  Connections
  {
    target: pluginController
    function onPluginsChanged() { plugin_invite_screen.refresh() }
    function onSessionsChanged() { plugin_invite_screen.refresh() }
    function onInvitableUsersReady( plugin_id, mode_id, users )
    {
      if( plugin_id === plugin_invite_screen.pluginId && mode_id === plugin_invite_screen.modeId )
        plugin_invite_screen.takeCandidates( users )
    }
    function onInviteFinished( plugin_id, mode_id, outcome )
    {
      if( !plugin_invite_screen.inviting || plugin_id !== plugin_invite_screen.pluginId || mode_id !== plugin_invite_screen.modeId )
        return
      plugin_invite_screen.inviting = false
      // Refusals come as pluginController's notice; the picker stays only when nothing went out.
      if( outcome.sessionId.length > 0 )
        plugin_invite_screen.StackView.view.back()
    }
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: plugin_invite_screen.modeFields.name ? qsTr( "%1 · %2", "plugin name · mode name" ).arg( plugin_invite_screen.pluginFields.name || "" ).arg( plugin_invite_screen.modeFields.name ) : ( plugin_invite_screen.pluginFields.name || "" )
      subtitle: plugin_invite_screen.singleChoice ? qsTr( "Pick who to invite" )
                : plugin_invite_screen.minOthers === plugin_invite_screen.maxOthers ? qsTr( "Pick %n participant(s)", "", plugin_invite_screen.minOthers )
                : qsTr( "Pick %1 to %2 participants" ).arg( plugin_invite_screen.minOthers ).arg( plugin_invite_screen.maxOthers )
      onBackRequested: plugin_invite_screen.StackView.view.back()
    }

    ListView
    {
      id: candidates_list_view
      objectName: "pluginCandidateList"
      Layout.fillWidth: true
      Layout.maximumWidth: plugin_invite_screen.StackView.view?.readableWidth ?? Number.POSITIVE_INFINITY // centred, as every page's cards
      Layout.alignment: Qt.AlignHCenter
      Layout.fillHeight: true
      clip: true
      model: plugin_invite_screen.candidates
      // The row the arrows reach shows the keyboard's focus; the list moves by itself.
      Keys.onPressed: ( event ) => ListKeyboard.showRowReached( candidates_list_view, event )

      delegate: MemberRow
      {
        readonly property bool selected: plugin_invite_screen.isSelected( modelData.userId )
        width: ListView.view.width
        userId: modelData.userId
        avatarVersion: modelData.avatarVersion
        displayName: modelData.displayName
        colorHex: modelData.colorHex
        desaturated: !modelData.isOnline
        // Someone not a contact yet: picking them adds them, as an invitation to a group does -- the same words.
        subtitle: modelData.becomesContact === true ? qsTranslate( "AddGroupMemberScreen", "Becomes your contact" )
                : modelData.reasonText.length > 0 ? modelData.reasonText : ( modelData.isOnline ? qsTr( "Online" ) : "" )
        opacity: modelData.invitable ? 1 : 0.5
        clickable: modelData.invitable
        choosable: true
        tickable: modelData.invitable
        ticked: selected
        onClicked: plugin_invite_screen.toggle( modelData.userId )
        trailing: Icon
        {
          visible: selected
          name: "check"
          color: theme.accentColor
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

    // The page's way on, pinned under the list: it keeps clear of the phone's edges itself.
    PinnedActionBar
    {
      Layout.fillWidth: true
      readableWidth: candidates_list_view.width

      ActionButton
      {
        objectName: "pluginInviteButton"
        wide: true
        Layout.fillWidth: true
        kind: "filled"
        iconName: "send"
        mirrorInRtl: true
        enabled: !plugin_invite_screen.inviting && plugin_invite_screen.selectedUserIds.length >= plugin_invite_screen.minOthers && plugin_invite_screen.selectedUserIds.length <= plugin_invite_screen.maxOthers
        text: plugin_invite_screen.selectedUserIds.length > 0
          ? qsTr( "Invite %n participant(s)", "", plugin_invite_screen.selectedUserIds.length )
          //: A button: the verb.
          : qsTr( "Invite" )
        onClicked:
        {
          plugin_invite_screen.inviting = true
          pluginController.invite( plugin_invite_screen.pluginId, plugin_invite_screen.modeId, plugin_invite_screen.selectedUserIds )
        }
      }
    }
  }
}
