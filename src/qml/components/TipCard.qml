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

// The tip of the day at the head of the Chats list (ListSearchHeader's
// below), scrolling away with it: the bulb, the tip's text on three lines
// with "Read more" at the end of the third, a cross that puts it away (OK:
// the tip is seen). "Read more" unfolds the whole text with "No more tips"
// and "OK" under it: whoever tires of tips stops them where they see them. "No more tips" leaves, where the card was, the line
// saying where tips come back, for a few seconds.
// **Deliberately no title and no heading**: the bulb and the card's colour
// say it is a tip, and the text is what the person acts on; the title names
// the card for a screen reader and indexes the "All tips" page. A tip that
// fits in three lines has no "Read more". **Elided for the eye only**: the text's
// accessible name is the whole tip, folded or not.
// **Deliberately the tip's own words styled**: the text is ours, never data,
// and its words in ** are what the person looks for on the screen, so they
// are bold, as on the website's page of tips.
// Shown only while tipController.cardShown: a tip, and nothing on top of
// the window (SmartTopBars), or asked for from the menu.
Item
{
  id: tip_card

  /** The line after "No more tips" is showing. */
  property bool offLineShown: false
  /** The whole text is shown, with the card's buttons. */
  property bool unfolded: false
  /** How many lines the folded text shows. */
  readonly property int foldedLines: 3
  /** The text runs past them: "Read more" is offered. */
  readonly property bool folds: measure.lineCount > foldedLines
  /** The space between the card's frame and what is above it; 0 where that has its own. */
  property real spaceAbove: 8
  /** The space between the card's frame and the first row. */
  readonly property real spaceBelow: 8
  /** Folded, the last line as it is laid out: where it starts and what its words take, for the dots; its middle, for the dots and the button. */
  property real lastLineX: 0
  property real lastLineWords: 0
  property real lastLineCentre: 0

  objectName: "tipCard"
  // The last line's room for "… Read more" is decided as each line is laid out: laid out again when it changes.
  onFoldsChanged: tip_text.forceLayout()
  onUnfoldedChanged: tip_text.forceLayout()
  width: parent ? parent.width : 0
  visible: tipController.cardShown || offLineShown
  implicitHeight: visible ? spaceAbove + card.implicitHeight + spaceBelow : 0
  height: implicitHeight
  Accessible.role: Accessible.Grouping
  //: The tip card's name for a screen reader: %1 the tip's title.
  Accessible.name: tip_card.offLineShown ? off_label.text : qsTr( "Tip: %1" ).arg( tipController.currentTitle )

  Connections
  {
    target: tipController
    function onCurrentTipChanged() { tip_card.unfolded = false }
  }

  Timer
  {
    id: off_line_timer
    interval: 6000
    onTriggered: tip_card.offLineShown = false
  }

  // The text laid out whole, unseen: how many lines it takes at this width.
  Text
  {
    id: measure
    visible: false
    width: tip_text.width
    textFormat: Text.StyledText // styled: our own words, escaped by TipController, the ** words in bold
    text: tip_text.text
    font: tip_text.font
    wrapMode: Text.WordWrap // fits: never shown, it only counts the lines
  }

  Rectangle
  {
    id: card
    objectName: "tipCardFrame"
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.top: parent.top
    anchors.leftMargin: theme.pageMargin
    anchors.rightMargin: theme.pageMargin
    anchors.topMargin: tip_card.spaceAbove
    implicitHeight: content_column.implicitHeight + 16
    radius: theme.cardRadius
    color: theme.infoBannerColor
    border.color: theme.infoBannerBorderColor
    border.width: 1

    ColumnLayout
    {
      id: content_column
      anchors.left: parent.left
      anchors.right: parent.right
      anchors.top: parent.top
      anchors.leftMargin: 12
      anchors.rightMargin: 4
      anchors.topMargin: 8
      spacing: 4

      PlainLabel
      {
        id: off_label
        objectName: "tipOffLine"
        Layout.fillWidth: true
        Layout.rightMargin: 8
        Layout.bottomMargin: 4
        visible: tip_card.offLineShown
        //: Said once where the tip card was, after "No more tips".
        text: qsTr( "Tips are off. Turn them on again in Settings > Appearance." )
        wrapMode: Text.WordWrap
        color: theme.textPrimaryColor
      }

      RowLayout
      {
        Layout.fillWidth: true
        visible: !tip_card.offLineShown
        spacing: 8

        Icon
        {
          Layout.alignment: Qt.AlignTop
          Layout.topMargin: 2
          name: "bulb"
          size: 18
          color: theme.accentColor
          Accessible.ignored: true
        }

        Item
        {
          Layout.fillWidth: true
          Layout.alignment: Qt.AlignTop
          implicitHeight: tip_text.implicitHeight

          Label
          {
            id: tip_text
            objectName: "tipText"
            width: parent.width
            textFormat: Text.StyledText // styled: our own words, escaped by TipController, the ** words in bold
            text: tipController.currentText
            wrapMode: Text.WordWrap
            // **Not elided**: Qt elides at the full width, under the button; the
            // text stops at a word of the last line, shortened to leave
            // "… Read more" its room, and the dots are drawn after that word.
            maximumLineCount: tip_card.unfolded ? 1000 : tip_card.foldedLines
            color: theme.textPrimaryColor
            Accessible.name: tipController.currentPlainText
            onLineLaidOut: function( line )
            {
              if( !tip_card.folds || tip_card.unfolded || line.number !== tip_card.foldedLines - 1 )
                return
              const button_room = more_button.width + 4
              line.width = Math.max( 0, line.width - button_room - dots.width )
              if( LayoutMirroring.enabled ) // the button is at the left, the line after it
                line.x = button_room + ( effectiveHorizontalAlignment === Text.AlignRight ? dots.width : 0 )
              // Read once the width is set: the words that stay on the line. A right-to-left text ends the line at its right, the dots before it.
              tip_card.lastLineWords = line.implicitWidth
              tip_card.lastLineX = line.x + ( effectiveHorizontalAlignment === Text.AlignRight ? line.width - line.implicitWidth : 0 )
              tip_card.lastLineCentre = line.y + line.height / 2
            }
          }

          // Folded, the dots right after the last word...
          Text
          {
            id: dots
            objectName: "tipDots"
            readonly property bool leftOfTheWords: tip_text.effectiveHorizontalAlignment === Text.AlignRight
            visible: more_button.visible
            x: leftOfTheWords ? tip_card.lastLineX - width : tip_card.lastLineX + tip_card.lastLineWords
            y: tip_card.lastLineCentre - height / 2
            textFormat: Text.PlainText
            text: "\u2026" // fits: one character, never translated
            font: tip_text.font
            color: theme.textPrimaryColor
            Accessible.ignored: true
            onWidthChanged: tip_text.forceLayout()
          }

          // ...and "Read more" at the line's end.
          ActionButton
          {
            id: more_button
            objectName: "tipMoreButton"
            visible: tip_card.folds && !tip_card.unfolded
            anchors.right: parent.right
            y: tip_card.lastLineCentre - height / 2
            kind: "text"
            //: The tip card's button at the end of the folded text: shows the whole tip. Short: it ends a line of text.
            text: qsTr( "Read more" )
            onClicked: tip_card.unfolded = true
            onWidthChanged: tip_text.forceLayout()
          }
        }

        IconButton
        {
          objectName: "tipCloseButton"
          Layout.alignment: Qt.AlignTop
          Layout.topMargin: -12
          name: "close"
          subtle: true
          //: The tip card's cross, the same as its OK: this tip is seen and will not come back.
          text: qsTr( "OK" )
          onClicked: tipController.gotIt()
        }
      }

      PlainLabel
      {
        objectName: "tipAllSeen"
        Layout.fillWidth: true
        Layout.leftMargin: 26
        Layout.rightMargin: 8
        visible: !tip_card.offLineShown && tipController.allSeen
        //: On the tip card asked for from the menu when every tip is seen: the tips start again.
        text: qsTr( "You have seen every tip. Here they are again from the first." )
        wrapMode: Text.WordWrap
        color: theme.textSecondaryColor
      }

      ButtonFlow
      {
        Layout.fillWidth: true
        Layout.rightMargin: 8
        visible: !tip_card.offLineShown && tip_card.unfolded
        spacing: 8

        ActionButton
        {
          objectName: "tipGotItButton"
          kind: "filled"
          //: The tip card's button: this tip is seen and will not come back.
          text: qsTr( "OK" )
          onClicked: tipController.gotIt()
        }

        ActionButton
        {
          objectName: "tipNoMoreButton"
          //: The tip card's other button: no tip appears any more (back on in Settings > Appearance).
          text: qsTr( "No more tips" )
          onClicked:
          {
            tipController.noMoreTips()
            tip_card.offLineShown = true
            off_line_timer.restart()
          }
        }
      }
    }
  }
}
