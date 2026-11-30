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
import "ArchiveText.js" as ArchiveText

// The way from a chat to its history of BeeBEEP 5.x: shown only when the
// chat has one. The whole card is the button -- no "Open" -- and its
// chevron says another screen opens; that screen's own back brings the
// person here again. Above the encryption note in the chat (so before its
// first message, where the 5.x put a saved history), and on the contact's
// or the group's screen.
AbstractButton
{
  id: archive_card
  objectName: "archiveCard"

  /** chatArchiveListModel.archiveForChat()'s map; empty hides the card. */
  property var archive: ({})
  readonly property bool hasArchive: !!archive.archiveId
  readonly property string detailText: hasArchive
    ? ArchiveText.summary( archive.entryCount, archive.firstAt, archive.lastAt, appController.languageLocale ) : ""

  visible: hasArchive
  text: qsTr( "Earlier messages from BeeBEEP 5.x" )
  padding: 12
  focusPolicy: Qt.StrongFocus
  hoverEnabled: true
  Accessible.role: Accessible.Button
  Accessible.name: text
  Accessible.description: detailText
  Accessible.onPressAction: archive_card.clicked()
  Keys.onReturnPressed: archive_card.clicked()
  Keys.onEnterPressed: archive_card.clicked()

  HoverHandler { cursorShape: Qt.PointingHandCursor }

  background: Rectangle
  {
    radius: theme.chipRadius
    color: archive_card.down ? theme.accentSoftColor : theme.surfaceColor
    border.color: theme.dividerColor
    border.width: 1

    // The keyboard's focus (a tap never gives it), in the accent colour.
    Rectangle
    {
      objectName: "focusRing"
      visible: archive_card.visualFocus
      anchors.fill: parent
      anchors.margins: 2
      radius: theme.chipRadius
      color: "transparent"
      border.width: 2
      border.color: theme.accentColor
    }
  }

  contentItem: RowLayout
  {
    spacing: 12

    Rectangle
    {
      Layout.preferredWidth: 36
      Layout.preferredHeight: 36
      Layout.alignment: Qt.AlignVCenter
      radius: 18
      color: theme.honeySoftColor
      Accessible.ignored: true

      Icon
      {
        anchors.centerIn: parent
        name: "archive"
        size: 18
        color: theme.textOnHoneyColor
      }
    }

    ColumnLayout
    {
      Layout.fillWidth: true
      spacing: 2

      PlainLabel
      {
        Layout.fillWidth: true
        text: archive_card.text
        wrapMode: Text.Wrap
        color: theme.textPrimaryColor
        font.weight: Font.DemiBold
        Accessible.ignored: true
      }

      PlainLabel
      {
        Layout.fillWidth: true
        text: archive_card.detailText
        wrapMode: Text.Wrap
        color: theme.textSecondaryColor
        font.pointSize: theme.fontSizeCaption
        Accessible.ignored: true
      }
    }

    Icon
    {
      Layout.alignment: Qt.AlignVCenter
      name: "chevron-right"
      mirrorInRtl: true
      size: 20
      color: theme.textSecondaryColor
      Accessible.ignored: true
    }
  }
}
