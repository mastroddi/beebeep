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

// Every tip of this platform, to read again whenever the person likes:
// pushed from SettingsAppearanceScreen.qml's "All tips" row. Each tip its
// title in bold over its text, in the card's own words (the key filled in,
// the words to look for in bold), in the list's order. Read only: reading a
// tip here does not mark it seen, so the card still brings it in its turn.
// The website's page of tips says the same words.
Item
{
  id: all_tips_screen

  /** Every tip of this platform, in the list's order. */
  readonly property var tips: tipController.allTips()
  /** The list is taller than its view: the count line says to scroll, and the scroll bar stays in sight. */
  readonly property bool overflows: tips_flickable.contentHeight > tips_flickable.height + 1

  // Said once as the page opens, as the line is read: how many there are, and whether more lies below.
  Component.onCompleted: Qt.callLater( function() { count_line.Accessible.announce( count_line.text, Accessible.Polite ) } )

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      //: The page listing every tip, from Settings > Appearance.
      title: qsTr( "Tips" )
      onBackRequested: all_tips_screen.StackView.view.back()
    }

    // A caption over the list, never scrolled away: the count, and where the
    // list is taller than its view, that the rest is below -- a page whose
    // last card ends just above the tab bar reads as complete without it.
    // Never "scroll" when nothing is below.
    PlainLabel
    {
      id: count_line
      objectName: "allTipsCount"
      Layout.fillWidth: true
      Layout.maximumWidth: all_tips_screen.StackView.view?.readableWidth ?? all_tips_screen.width
      Layout.alignment: Qt.AlignHCenter
      Layout.leftMargin: 16
      Layout.rightMargin: 16
      Layout.topMargin: 12
      wrapMode: Text.WordWrap
      color: theme.textSecondaryColor
      text: all_tips_screen.overflows
        ? qsTr( "%n tip(s): scroll down to see them all.", "", all_tips_screen.tips.length )
        : qsTr( "%n tip(s)", "", all_tips_screen.tips.length )
      Accessible.role: Accessible.StaticText
      Accessible.name: text
    }

    Flickable
    {
      id: tips_flickable
      Layout.fillWidth: true
      Layout.fillHeight: true
      contentWidth: width
      contentHeight: content_column.implicitHeight + 32
      clip: true
      // In sight all the while the list overflows, on a phone too: the line above names it, the bar shows where.
      ScrollBar.vertical: PageScrollBar
      {
        flickable: tips_flickable
        policy: all_tips_screen.overflows ? ScrollBar.AlwaysOn : ScrollBar.AsNeeded
      }

      ColumnLayout
      {
        id: content_column
        // At most its stack's readable width, centred: cards do not stretch across a wide window.
        width: Math.min( parent.width - 32, all_tips_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 16
        spacing: 14

        Repeater
        {
          model: all_tips_screen.tips

          delegate: Rectangle
          {
            id: tip_item
            required property var modelData

            objectName: "allTipsItem"
            Layout.fillWidth: true
            implicitHeight: tip_column.implicitHeight + 24
            radius: theme.cardRadius
            color: theme.surfaceColor
            border.color: theme.dividerColor
            border.width: 1
            Accessible.role: Accessible.StaticText
            Accessible.name: tip_item.modelData.title + ". " + tip_item.modelData.plainText

            ColumnLayout
            {
              id: tip_column
              anchors.left: parent.left
              anchors.right: parent.right
              anchors.top: parent.top
              anchors.margins: 12
              spacing: 6

              RowLayout
              {
                Layout.fillWidth: true
                spacing: 8

                Icon
                {
                  Layout.alignment: Qt.AlignTop
                  name: "bulb"
                  size: 18
                  color: theme.accentColor
                  Accessible.ignored: true
                }

                PlainLabel
                {
                  objectName: "allTipsTitle"
                  Layout.fillWidth: true
                  text: tip_item.modelData.title
                  font.bold: true
                  wrapMode: Text.WordWrap
                  color: theme.textPrimaryColor
                  Accessible.ignored: true
                }
              }

              Label
              {
                objectName: "allTipsText"
                Layout.fillWidth: true
                Layout.leftMargin: 26
                textFormat: Text.StyledText // styled: our words, escaped by TipController, the ** words in bold
                text: tip_item.modelData.text
                wrapMode: Text.WordWrap
                color: theme.textPrimaryColor
                Accessible.ignored: true
              }
            }
          }
        }
      }
    }
  }
}
