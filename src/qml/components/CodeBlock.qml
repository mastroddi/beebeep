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

// A code message inside its bubble (MessageBubble.qml): a header with the
// language its sender named ("Code" when none), Copy and Open as the grey
// icons of a value, then the first lines of the code in the platform's
// fixed font, each line as it was written -- never wrapped, a long one
// scrolled sideways -- and, past them, how many lines are left.
//
// **The block shows a part, never the whole**: the lines it shows are
// ChatMessageListModel's (its CodeRole), and the rest is read in the
// viewer Open pushes. There is no "Show all" that grows the block in the
// chat. **Copy copies all of it**, whatever the block shows.
//
// **Never read as prose**: the text is plain text, or the escaped rich
// text the model builds only to tint the words a search found -- no
// mention, no link, no emoji is looked for in it.
Item
{
  id: code_block

  /** The code as ChatMessageListModel's CodeRole carries it: language, lineCount, previewText, previewRichText, hiddenLineCount. */
  property var fields: ({})
  readonly property string language: code_block.fields.language || ""
  readonly property int lineCount: code_block.fields.lineCount || 0
  readonly property int hiddenLineCount: code_block.fields.hiddenLineCount || 0
  readonly property bool isStyled: ( code_block.fields.previewRichText || "" ).length > 0
  /** The widest the block asks for: the bubble sizes itself by it, up to its cap. */
  readonly property real naturalWidth: Math.max( 240, header_row.implicitWidth, code_text.implicitWidth + 2 * code_frame.padding )

  /** Copy was pressed: the whole code goes to the clipboard (the caller's, which knows the message). */
  signal copyRequested()
  /** Open was pressed: the whole code in the viewer. */
  signal openRequested()

  /** Shows "Copied" at Copy for a moment, as every copy of a value does. */
  function confirmCopied()
  {
    copy_button.confirm( qsTr( "Copied" ) )
  }

  implicitHeight: block_column.implicitHeight
  Accessible.role: Accessible.Grouping
  Accessible.name: code_block.language.length > 0
                   ? qsTr( "Code in %1, %n line(s)", "", code_block.lineCount ).arg( code_block.language )
                   : qsTr( "Code, %n line(s)", "", code_block.lineCount )

  Column
  {
    id: block_column
    width: parent.width
    spacing: 2

    Row
    {
      id: header_row
      width: parent.width
      spacing: 0

      PlainText
      {
        id: language_label
        objectName: "codeLanguageText"
        anchors.verticalCenter: parent.verticalCenter
        width: Math.max( 0, header_row.width - copy_button.width - open_button.width )
        text: code_block.language.length > 0 ? code_block.language : qsTr( "Code" )
        color: theme.textSecondaryColor
        font.pointSize: theme.fontSizeCaption
        font.bold: true
        elide: Text.ElideRight
        Accessible.ignored: true // the block's own name says it
      }

      IconButton
      {
        id: copy_button
        objectName: "codeCopyButton"
        subtle: true
        name: "copy"
        text: qsTr( "Copy" )
        onClicked: code_block.copyRequested()
      }

      IconButton
      {
        id: open_button
        objectName: "codeOpenButton"
        subtle: true
        name: "arrow-up-right"
        //: A button: the verb.
        text: qsTr( "Open" )
        onClicked: code_block.openRequested()
      }
    }

    Rectangle
    {
      id: code_frame
      readonly property int padding: 8
      width: parent.width
      height: code_flick.height + 2 * code_frame.padding
      radius: theme.chipRadius
      color: theme.chatBackgroundColor
      border.width: 1
      border.color: theme.dividerColor

      // Sideways only: the block's height is its lines', so the chat's own
      // vertical scroll is never caught here.
      Flickable
      {
        id: code_flick
        x: code_frame.padding
        y: code_frame.padding
        width: code_frame.width - 2 * code_frame.padding
        height: code_text.implicitHeight
        contentWidth: code_text.implicitWidth
        contentHeight: code_text.implicitHeight
        flickableDirection: Flickable.HorizontalFlick
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        interactive: contentWidth > width

        ScrollBar.horizontal: ScrollBar
        {
          policy: code_flick.interactive ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
        }

        Text
        {
          id: code_text
          objectName: "codePreviewText"
          // A tab drawn as four spaces, as an editor shows it: a Text has no tab stop of its own. Copy gives the tab.
          text: code_block.isStyled ? code_block.fields.previewRichText : ( code_block.fields.previewText || "" ).replace( /\t/g, "    " )
          textFormat: code_block.isStyled ? Text.RichText : Text.PlainText
          wrapMode: Text.NoWrap
          font.family: themeController.fixedFontFamily
          color: theme.textPrimaryColor
          Accessible.role: Accessible.StaticText
          Accessible.name: code_block.fields.previewText || ""
        }
      }
    }

    PlainText
    {
      objectName: "codeHiddenLinesText"
      visible: code_block.hiddenLineCount > 0
      width: parent.width
      text: qsTr( "%n more line(s): Open to read them all", "", code_block.hiddenLineCount )
      color: theme.textSecondaryColor
      font.pointSize: theme.fontSizeCaption
      wrapMode: Text.Wrap
    }
  }
}
