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

// Pushed by GroupDetailScreen.qml's own "Edit administrators" row, with
// a groupId property -- the full member list as MemberRows with a
// checkbox per row (checked == currently an admin), so promoting/demoting
// several members at once doesn't require finding each one inline in the
// (potentially long) member list the way the old single-row checkbox did.
// chatListModel.setGroupAdmin() is already exposed and already admin-gated
// by Core itself; this screen just offers a dedicated, selectable-list
// surface for calling it, same as GroupDetailScreen.qml's own remove-member
// button reuses removeUserFromGroup() rather than needing a new Core
// method. Own admin status is never editable here -- see
// leaveGroup()'s own doc comment on why leaving (the only self-service
// action) stays a separate, dedicated row instead.
Item
{
  id: group_admins_edit_screen

  property var groupId: 0
  property var fields: ( {} )

  function refresh()
  {
    group_admins_edit_screen.fields = chatListModel.groupAsMap( group_admins_edit_screen.groupId )
  }

  Component.onCompleted: group_admins_edit_screen.refresh()

  Connections
  {
    target: chatListModel
    function onDataChanged() { group_admins_edit_screen.refresh() }
    function onModelReset() { group_admins_edit_screen.refresh() }
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "Edit administrators" )
      subtitle: group_admins_edit_screen.fields.name || ""
      onBackRequested: group_admins_edit_screen.StackView.view.back()
    }

    ListView
    {
      Layout.fillWidth: true
      Layout.maximumWidth: group_admins_edit_screen.StackView.view?.readableWidth ?? Number.POSITIVE_INFINITY // centred, as every page's cards
      Layout.alignment: Qt.AlignHCenter
      Layout.fillHeight: true
      clip: true
      model: group_admins_edit_screen.fields.memberIds || []

      delegate: MemberRow
      {
        readonly property var memberFields: userListModel.userAsMap( modelData )
        readonly property bool isSelf: modelData === appController.localUserId
        readonly property bool isAdminMember: ( group_admins_edit_screen.fields.adminIds || [] ).indexOf( modelData ) !== -1

        width: ListView.view.width
        userId: modelData
        avatarVersion: memberFields.avatarVersion || 0
        displayName: isSelf ? qsTr( "You" ) : ( memberFields.displayName || "" )
        avatarDisplayName: memberFields.displayName || ""
        colorHex: memberFields.colorHex || ""
        subtitle: isAdminMember ? qsTr( "Admin" ) : ""
        clickable: !isSelf
        onClicked: chatListModel.setGroupAdmin( group_admins_edit_screen.groupId, modelData, !isAdminMember )

        trailing: CheckBox
        {
          checked: isAdminMember
          enabled: !isSelf
          onToggled: chatListModel.setGroupAdmin( group_admins_edit_screen.groupId, modelData, checked )
        }
      }
    }
  }
}
