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
import "ListKeyboard.js" as ListKeyboard

// One of the people of the list, chosen among those other than one
// person: who a new identity is, or which chat a chat's messages
// join (UserListModel::otherPeople(), the most recently seen first). The
// caller gives the heading. A ConfirmDialog with no verb of its own: a row
// chosen closes it and says which, Cancel closes it.
ConfirmDialog
{
  id: contact_picker

  /** The person the choice is for, left out of the list. */
  property var forUserId: 0
  /** The rows, read when the dialog opens. */
  property var candidates: []

  /** A contact was chosen: its id and name. */
  signal contactChosen( var userId, string displayName )

  onAboutToShow: contact_picker.candidates = userListModel.otherPeople( contact_picker.forUserId )

  ListView
  {
    id: candidate_list
    objectName: "contactCandidateList"
    width: contact_picker.availableWidth
    height: Math.min( contentHeight, 320 )
    clip: true
    model: contact_picker.candidates
    activeFocusOnTab: true
    keyNavigationEnabled: true
    // The row the arrows reach shows the keyboard's focus; the list moves by itself.
    Keys.onPressed: ( event ) => ListKeyboard.showRowReached( candidate_list, event )

    delegate: ItemDelegate
    {
      id: candidate_row

      required property var modelData
      required property int index

      objectName: "contactCandidate" + index
      width: candidate_list.width
      padding: 0
      topPadding: 8
      bottomPadding: 8
      focusPolicy: Qt.StrongFocus
      text: candidate_row.modelData.displayName
      Accessible.role: Accessible.Button
      Accessible.name: candidate_row.modelData.displayName
      Accessible.onPressAction: candidate_row.clicked()
      Keys.onReturnPressed: candidate_row.clicked()
      Keys.onEnterPressed: candidate_row.clicked()
      onClicked:
      {
        contact_picker.close()
        contact_picker.contactChosen( candidate_row.modelData.userId, candidate_row.modelData.displayName )
      }

      background: Rectangle
      {
        color: candidate_row.down ? theme.accentSoftColor : "transparent"
        border.width: candidate_row.visualFocus ? 2 : 0
        border.color: theme.accentColor
      }

      contentItem: RowLayout
      {
        spacing: 12

        AvatarImage
        {
          Layout.preferredWidth: theme.avatarListSize
          Layout.preferredHeight: theme.avatarListSize
          Layout.alignment: Qt.AlignVCenter
          userId: candidate_row.modelData.userId
          avatarVersion: candidate_row.modelData.avatarVersion
          displayName: candidate_row.modelData.displayName
          colorHex: candidate_row.modelData.colorHex
          Accessible.ignored: true
        }

        PlainLabel
        {
          Layout.fillWidth: true
          text: candidate_row.modelData.displayName
          elide: Text.ElideRight
          color: theme.textPrimaryColor
          Accessible.ignored: true
        }
      }
    }
  }
}
