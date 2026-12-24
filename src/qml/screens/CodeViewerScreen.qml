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
import QtQuick.Dialogs
import QtQuick.Layouts
import "../components"

// A code message read whole: what a code block's Open pushes over the
// conversation, on every platform. The lines with their numbers, in the
// platform's fixed font, not wrapped unless "Wrap lines" says so; a search
// that tints every match (the chat's own rule: case and accents ignored);
// Copy; "Save as..." through the system's dialog; a smaller or larger
// text, remembered.
//
// **Read only, deliberately**: the code is sent, never worked on here --
// no editing, no colouring by language. **Nothing written to disk unless
// asked**: the code stays in the encrypted database until the person
// saves it themselves.
Item
{
  id: viewer_screen
  objectName: "codeViewerScreen"

  /** The whole code, as the message holds it. */
  property string code
  /** The language its sender named; empty when not told. */
  property string language
  /** Who sent it and when, for the header's second line. */
  property string subtitle
  /** A text or code sent as a file: its name, the title and what "Save as..." offers; empty for a code block. */
  property string fileName
  /** The search's words; empty shows the plain code. */
  property alias query: search_field.text
  // The newline that ends the code opens no line, as in the block.
  readonly property var lines: ( viewer_screen.code.endsWith( "\n" ) ? viewer_screen.code.slice( 0, -1 ) : viewer_screen.code ).split( "\n" )
  readonly property int matchCount: viewer_screen.query.trim().length > 0 ? codeViewer.matchCount( viewer_screen.code, viewer_screen.query ) : 0
  readonly property real codePointSize: theme.fontSizeBody + codeViewer.fontStep

  /** Shows message at the foot for a moment and says it to a screen reader. */
  function showNotice( message )
  {
    notice_label.text = message
    notice_timer.restart()
    viewer_screen.Accessible.announce( message, Accessible.Polite )
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: viewer_screen.fileName.length > 0 ? viewer_screen.fileName : viewer_screen.language.length > 0 ? viewer_screen.language : qsTr( "Code" )
      subtitle: viewer_screen.subtitle
      onBackRequested: viewer_screen.StackView.view.back()

      actions: [
        IconButton
        {
          objectName: "codeViewerSearchButton"
          name: "search"
          //: The verb: a button, or the hint of a search field.
          text: qsTr( "Search" )
          onClicked:
          {
            search_row.visible = !search_row.visible
            if( search_row.visible )
              search_field.forceActiveFocus()
            else
              search_field.text = ""
          }
        },
        IconButton
        {
          objectName: "codeViewerCopyButton"
          name: "copy"
          text: qsTr( "Copy" )
          onClicked:
          {
            clipboardController.setText( viewer_screen.code ) // copies: the toolbar's command, its notice the page's
            viewer_screen.showNotice( qsTr( "Copied" ) )
          }
        },
        IconButton
        {
          objectName: "codeViewerSaveButton"
          name: "export"
          text: qsTr( "Save as..." )
          onClicked:
          {
            save_dialog.selectedFile = save_dialog.currentFolder + "/" + ( viewer_screen.fileName.length > 0 ? viewer_screen.fileName : codeViewer.fileNameFor( viewer_screen.language ) )
            save_dialog.open()
          }
        }
      ]
    }

    RowLayout
    {
      id: search_row
      objectName: "codeViewerSearchRow"
      visible: false
      Layout.fillWidth: true
      Layout.leftMargin: 12
      Layout.rightMargin: 12
      Layout.topMargin: 8
      spacing: 8

      // enter: nothing to press: every match is marked as it is typed
      TextField
      {
        id: search_field
        objectName: "codeViewerSearchField"
        inputMethodHints: Qt.ImhNoFullscreen
        Layout.fillWidth: true
        placeholderText: qsTr( "Search in the code" )
        color: theme.textPrimaryColor
        Accessible.name: qsTr( "Search in the code" )
        Accessible.description: match_label.text
        Keys.onEscapePressed:
        {
          search_field.text = ""
          search_row.visible = false
        }
      }

      PlainLabel
      {
        id: match_label
        objectName: "codeViewerMatchLabel"
        visible: viewer_screen.query.trim().length > 0
        text: viewer_screen.query.trim().length < codeViewer.minimumQueryLength
              ? qsTr( "Type at least %1 characters" ).arg( codeViewer.minimumQueryLength )
              : viewer_screen.matchCount > 0 ? qsTr( "%n match(es)", "", viewer_screen.matchCount ) : qsTr( "Not found" ) // fits: a few words beside the search field, which gives way
        color: theme.textSecondaryColor
        font.pointSize: theme.fontSizeCaption
        Accessible.role: Accessible.StaticText
        Accessible.name: text
      }
    }

    Rectangle
    {
      Layout.fillWidth: true
      Layout.fillHeight: true
      Layout.margins: 12
      radius: theme.cardRadius
      color: theme.chatBackgroundColor
      border.width: 1
      border.color: theme.dividerColor

      Flickable
      {
        id: code_flick
        anchors.fill: parent
        anchors.margins: 8
        clip: true
        contentWidth: wrap_switch.checked ? width : code_row.implicitWidth
        contentHeight: code_row.implicitHeight
        boundsBehavior: Flickable.StopAtBounds

        ScrollBar.vertical: ScrollBar {}
        ScrollBar.horizontal: ScrollBar { policy: wrap_switch.checked ? ScrollBar.AlwaysOff : ScrollBar.AsNeeded }

        Row
        {
          id: code_row
          spacing: 12

          // The line numbers: one per line of the code, never per wrapped line --
          // when the lines wrap, each number stands beside the first row of its line.
          Column
          {
            Repeater
            {
              model: viewer_screen.lines.length

              PlainText
              {
                required property int index
                width: number_metrics.advanceWidth( String( viewer_screen.lines.length ) )
                // Beside its line: a wrapped one's height, else one row as every line has.
                height: wrap_switch.checked ? line_measure.itemAt( index )?.height ?? implicitHeight : implicitHeight
                horizontalAlignment: Text.AlignRight
                text: index + 1
                color: theme.textSecondaryColor
                font.family: themeController.fixedFontFamily
                font.pointSize: viewer_screen.codePointSize
                Accessible.ignored: true
              }
            }
          }

          Column
          {
            id: code_column
            width: wrap_switch.checked ? code_flick.width - x : implicitWidth

            Repeater
            {
              id: line_measure
              model: viewer_screen.lines.length

              Text
              {
                required property int index
                objectName: "codeViewerLine" + index
                // An empty line drawn as one space, so it keeps its row beside its number: an empty Text has no height.
                readonly property string shownLine: viewer_screen.lines[ index ].length > 0 ? viewer_screen.lines[ index ] : " "
                width: wrap_switch.checked ? code_column.width : implicitWidth
                text: viewer_screen.query.trim().length > 0
                      ? codeViewer.richLine( shownLine, viewer_screen.query, theme.searchMatchColor )
                      : shownLine.replace( /\t/g, "    " ) // a tab as four spaces: a Text has no tab stop
                textFormat: viewer_screen.query.trim().length > 0 ? Text.RichText : Text.PlainText
                wrapMode: wrap_switch.checked ? Text.WrapAnywhere : Text.NoWrap
                color: theme.textPrimaryColor
                font.family: themeController.fixedFontFamily
                font.pointSize: viewer_screen.codePointSize
                Accessible.role: Accessible.StaticText
                Accessible.name: qsTr( "Line %1: %2" ).arg( index + 1 ).arg( viewer_screen.lines[ index ] )
              }
            }
          }
        }

        FontMetrics
        {
          id: number_metrics
          font.family: themeController.fixedFontFamily
          font.pointSize: viewer_screen.codePointSize
        }
      }
    }

    Label
    {
      id: notice_label
      objectName: "codeViewerNotice"
      textFormat: Text.PlainText
      Layout.fillWidth: true
      Layout.leftMargin: 12
      Layout.rightMargin: 12
      visible: notice_timer.running
      horizontalAlignment: Text.AlignHCenter
      color: theme.textSecondaryColor
      Accessible.role: Accessible.StaticText
      Accessible.name: text

      Timer
      {
        id: notice_timer
        interval: 2500
      }
    }

    // A Flow, not a row: on a phone at a large text size the switch and the two buttons do not fit
    // one line, and a row that cannot shrink widened the whole page past the window's edge.
    Flow
    {
      Layout.fillWidth: true
      Layout.leftMargin: 12
      Layout.rightMargin: 12
      Layout.bottomMargin: 12
      spacing: 8

      // Its label wraps when the text is large: alone on its line it would still run past a phone's edge.
      WrappingSwitch
      {
        id: wrap_switch
        objectName: "codeViewerWrapSwitch"
        width: Math.min( implicitWidth, parent.width )
        text: qsTr( "Wrap lines" )
        Accessible.name: text
      }

      ActionButton
      {
        objectName: "codeViewerSmallerButton"
        text: qsTr( "Smaller" )
        enabled: codeViewer.fontStep > codeViewer.minFontStep
        onClicked: codeViewer.fontStep = codeViewer.fontStep - 1
      }

      ActionButton
      {
        objectName: "codeViewerLargerButton"
        text: qsTr( "Larger" )
        enabled: codeViewer.fontStep < codeViewer.maxFontStep
        onClicked: codeViewer.fontStep = codeViewer.fontStep + 1
      }
    }
  }

  FileDialog
  {
    id: save_dialog
    fileMode: FileDialog.SaveFile
    onAccepted:
    {
      if( codeViewer.saveTo( save_dialog.selectedFile, viewer_screen.code ) )
        viewer_screen.showNotice( qsTr( "Saved." ) )
      else
        viewer_screen.showNotice( qsTr( "The file could not be written." ) )
    }
  }
}
