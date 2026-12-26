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

// One imported BeeBEEP 5.x chat, read only: its entries as the old client
// wrote them (cleaned), one rich text per entry. Links open what they name;
// an archived voice message plays in our own player. Search, Export to an
// .html file and Delete are the header's icons.
Item
{
  id: archive_viewer_screen
  objectName: "archiveViewerScreen"

  property string archiveId
  readonly property var archive: { chatArchiveListModel.revision; return chatArchiveListModel.archiveAsMap( archive_viewer_screen.archiveId ) }
  readonly property bool looked: StackView.status === StackView.Active && ( StackView.view?.shown ?? true )
  property bool searching: false
  property int currentMatch: -1
  /** What the last click could not do, shown above the actions and said once. */
  property string notice

  function showNotice( text )
  {
    archive_viewer_screen.notice = text
    archive_viewer_screen.Accessible.announce( text, Accessible.Polite )
  }

  function activateLink( link )
  {
    const action = chatArchiveEntryModel.linkAction( link )
    switch( action.action )
    {
    case "external":
    case "open":
      attachmentOpener.openLink( action.url.toString(), archive_viewer_screen.archive.title || "" ) // an old chat's link is a peer's: the same road as a received file
      archive_viewer_screen.notice = ""
      break
    case "missing":
      archive_viewer_screen.showNotice( qsTr( "%1 is no longer there." ).arg( action.path ) )
      break
    case "voice":
      chatArchiveEntryModel.playVoice( link )
      archive_viewer_screen.notice = ""
      break
    case "missingVoice":
      archive_viewer_screen.showNotice( qsTr( "The recording of this voice message is no longer there." ) )
      break
    case "network":
      attachmentOpener.openFile( action.path, archive_viewer_screen.archive.title || "" ) // never touched before the person agrees
      break
    }
  }

  // Ctrl+F (Shell.showSearch()): this history's own search, opened (never
  // closed: its button is the toggle) with the keyboard in its field.
  function revealChatSearch()
  {
    if( !archive_viewer_screen.searching )
    {
      archive_viewer_screen.searching = true
      archive_viewer_screen.currentMatch = -1
    }
    search_field.forceActiveFocus()
    return true
  }

  function goToMatch( backwards )
  {
    const row = chatArchiveEntryModel.nextMatch( archive_viewer_screen.currentMatch, backwards )
    archive_viewer_screen.currentMatch = row
    if( row >= 0 )
      entry_list_view.positionViewAtIndex( row, ListView.Center )
  }

  // The window's one entry model follows the viewer looked at, in its theme.
  onLookedChanged: if( looked ) chatArchiveEntryModel.archiveId = archive_viewer_screen.archiveId
  Component.onCompleted: if( looked ) chatArchiveEntryModel.archiveId = archive_viewer_screen.archiveId
  Binding { target: chatArchiveEntryModel; property: "metaColor"; value: theme.textSecondaryColor; when: archive_viewer_screen.looked }
  Binding { target: chatArchiveEntryModel; property: "iconColor"; value: theme.textSecondaryColor; when: archive_viewer_screen.looked }
  Binding { target: chatArchiveEntryModel; property: "backgroundColor"; value: theme.chatBackgroundColor; when: archive_viewer_screen.looked }
  Binding { target: chatArchiveEntryModel; property: "searchText"; value: archive_viewer_screen.searching ? search_field.text : ""; when: archive_viewer_screen.looked }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      screenItem: archive_viewer_screen
      title: archive_viewer_screen.archive.title ?? ""
      subtitle: qsTr( "From BeeBEEP 5.x, read only" )
      onBackRequested: archive_viewer_screen.StackView.view.back()

      // Search, Export, Delete: up here, away from the tab bar a thumb
      // reaches for on a phone; Delete still asks first.
      actions: [
        IconButton
        {
          objectName: "archiveSearchButton"
          name: archive_viewer_screen.searching ? "close" : "search"
          text: archive_viewer_screen.searching
            ? qsTr( "Close search" )
            //: The verb: a button, or the hint of a search field.
            : qsTr( "Search" )
          onClicked:
          {
            archive_viewer_screen.searching = !archive_viewer_screen.searching
            archive_viewer_screen.currentMatch = -1
            if( archive_viewer_screen.searching )
              search_field.forceActiveFocus()
          }
        },
        IconButton
        {
          objectName: "archiveExportButton"
          name: "export"
          text: qsTr( "Export" )
          enabled: !chatArchiveEntryModel.loading && entry_list_view.count > 0
          onClicked:
          {
            export_dialog.selectedFile = chatArchiveEntryModel.suggestedExportUrl()
            export_notice_dialog.open()
          }
        },
        IconButton
        {
          objectName: "archiveDeleteButton"
          name: "trash"
          text: qsTr( "Delete" )
          onClicked: delete_dialog.open()
        }
      ]
    }

    RowLayout
    {
      Layout.fillWidth: true
      Layout.leftMargin: 12
      Layout.rightMargin: 12
      Layout.topMargin: 8
      visible: archive_viewer_screen.searching
      spacing: 4

      SearchField
      {
        id: search_field
        objectName: "archiveSearchField"
        Layout.fillWidth: true
        placeholderText: qsTr( "Search in this chat" )
        Accessible.name: qsTr( "Search in this chat" )
        onTextChanged: archive_viewer_screen.currentMatch = -1
        Keys.onReturnPressed: archive_viewer_screen.goToMatch( false )
        Keys.onEnterPressed: archive_viewer_screen.goToMatch( false )
        Keys.onUpPressed: archive_viewer_screen.goToMatch( true )
        Keys.onDownPressed: archive_viewer_screen.goToMatch( false )
      }

      PlainLabel
      {
        id: match_count_label
        objectName: "archiveMatchCount"
        visible: search_field.text.trim().length > 0
        text: chatArchiveEntryModel.matchCount > 0 ? qsTr( "%n match(es)", "", chatArchiveEntryModel.matchCount ) : qsTr( "No match" ) // fits: a count beside the search field, which gives way
        color: theme.textSecondaryColor
        font.pointSize: theme.fontSizeCaption
        onTextChanged: function() { if( match_count_label.visible ) match_count_label.Accessible.announce( match_count_label.text, Accessible.Polite ) }
      }

      IconButton
      {
        name: "chevron-up"
        text: qsTr( "Previous match" )
        enabled: chatArchiveEntryModel.matchCount > 0
        onClicked: archive_viewer_screen.goToMatch( true )
      }

      IconButton
      {
        name: "chevron-down"
        text: qsTr( "Next match" )
        enabled: chatArchiveEntryModel.matchCount > 0
        onClicked: archive_viewer_screen.goToMatch( false )
      }
    }

    ListView
    {
      id: entry_list_view
      objectName: "archiveEntryList"
      Layout.fillWidth: true
      Layout.fillHeight: true
      clip: true
      spacing: 6
      topMargin: 12
      bottomMargin: 12
      // As approved on the mockup: 12 px from each side of the window.
      leftMargin: 12
      rightMargin: 12
      model: archive_viewer_screen.looked ? chatArchiveEntryModel : null
      activeFocusOnTab: true
      Accessible.role: Accessible.List
      //: A title: the noun, the list of archived chats.
      Accessible.name: archive_viewer_screen.archive.title ?? qsTr( "Archive" )

      delegate: Rectangle
      {
        id: entry_item

        required property int index
        required property string html
        required property string plainText
        required property bool isMatch

        width: ListView.view.width - ListView.view.leftMargin - ListView.view.rightMargin
        implicitHeight: entry_text.implicitHeight + ( isMatch ? 8 : 0 )
        radius: 4
        color: isMatch ? ( index === archive_viewer_screen.currentMatch ? theme.honeySoftColor : theme.accentSoftColor ) : "transparent"

        RichWordsText
        {
          id: entry_text
          objectName: "archiveEntryText"
          pictures: archivePictures // the import's icons and thumbnails, and nothing else its markup could name
          anchors.left: parent.left
          anchors.right: parent.right
          anchors.verticalCenter: parent.verticalCenter
          anchors.leftMargin: entry_item.isMatch ? 4 : 0
          anchors.rightMargin: entry_item.isMatch ? 4 : 0
          wrapMode: Text.Wrap
          color: theme.textPrimaryColor
          linkColor: theme.accentColor
          richWords: entry_item.html
          Accessible.role: Accessible.StaticText
          Accessible.name: entry_item.plainText
          onLinkActivated: function( link ) { archive_viewer_screen.activateLink( link ) }

          HoverHandler { cursorShape: entry_text.hoveredLink.length > 0 ? Qt.PointingHandCursor : Qt.ArrowCursor }
        }
      }

      BusyIndicator
      {
        anchors.centerIn: parent
        running: chatArchiveEntryModel.loading
        visible: running
        Accessible.name: qsTr( "Loading" )
      }

      Label
      {
        textFormat: Text.PlainText
        anchors.centerIn: parent
        width: parent.width - 48
        visible: chatArchiveEntryModel.loadFailed
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        text: qsTr( "This archive could not be read." )
        color: theme.textSecondaryColor
      }
    }

    NoticeBar
    {
      objectName: "archiveNotice"
      Layout.fillWidth: true
      visible: archive_viewer_screen.notice.length > 0
      text: archive_viewer_screen.notice
    }
  }

  // Said before the file is chosen: what leaves the encrypted database.
  ConfirmDialog
  {
    id: export_notice_dialog
    objectName: "archiveExportNotice"
    anchors.centerIn: parent
    width: Math.min( archive_viewer_screen.width * 0.9, 360 )
    heading: qsTr( "Export to a file?" )
    actions: ConfirmAction
    {
      text: qsTr( "Export" )
      accessibleName: qsTr( "Export the archive to a file" )
      onTriggered: export_dialog.open()
    }

    Label
    {
      textFormat: Text.PlainText
      // availableWidth, not parent.width: the Dialog's own implicitHeight binding loop otherwise.
      width: export_notice_dialog.availableWidth
      wrapMode: Text.WordWrap
      text: qsTr( "The exported file is not encrypted: anyone who can open it can read these messages." )
    }
  }

  FileDialog
  {
    id: export_dialog
    fileMode: FileDialog.SaveFile
    nameFilters: [ qsTr( "Web page (*.html)" ) ]
    defaultSuffix: "html"
    onAccepted:
    {
      if( chatArchiveEntryModel.exportTo( export_dialog.selectedFile ) )
        archive_viewer_screen.showNotice( qsTr( "Exported." ) )
      else
        archive_viewer_screen.showNotice( qsTr( "The file could not be written." ) )
    }
  }

  ConfirmDialog
  {
    id: delete_dialog
    objectName: "archiveDeleteDialog"
    anchors.centerIn: parent
    width: Math.min( archive_viewer_screen.width * 0.9, 360 )
    heading: qsTr( "Delete this archive?" )
    actions: ConfirmAction
    {
      text: qsTr( "Delete" )
      accessibleName: qsTr( "Delete the archive" )
      destructive: true
      onTriggered:
      {
        chatArchiveListModel.remove( archive_viewer_screen.archiveId )
        archive_viewer_screen.StackView.view.back()
      }
    }

    Label
    {
      textFormat: Text.PlainText
      width: delete_dialog.availableWidth
      wrapMode: Text.WordWrap
      text: qsTr( "Its messages will be gone from this device. Importing BeeBEEP 5.x again brings them back while its files are still there." )
    }
  }
}
