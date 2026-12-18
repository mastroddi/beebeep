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
import "../components/DateTimeFormat.js" as DateTimeFormat
import "../components/FileSizeText.js" as FileSizeText

// The catalogue: what BeeBEEP's site offers to install, in two sections.
// Read when this screen opens, never in the background; what was read last
// shows at once. Pushed from the Apps tab's row and from Settings > Emoji and
// stickers.
SettingsPage
{
  id: catalogue_page
  objectName: "catalogueScreen"
  title: qsTr( "Catalogue" )

  // The words of the Styles section, still to come: worded and translated
  // before its code. **Deliberately never called until then**: a function,
  // not a property, so no instance holds the list.
  function styleWords()
  {
    return [
      //: The third section's header: colors, corners and chat backgrounds to install.
      QT_TR_NOOP( "Styles" ),
      //: An installed style's button: uses this style now. As in Settings > Appearance > Style.
      QT_TR_NOOP( "Turn on" ),
      //: The name a screen reader says for Turn on: %1 the style's name.
      QT_TR_NOOP( "Turn on %1" ),
      //: The state of the style turned on, with no button.
      QT_TR_NOOP( "On" )
    ]
  }

  readonly property CatalogueScope scope: CatalogueScope {}
  readonly property bool showsMiniApps: catalogue_page.scope.showsMiniApps
  readonly property bool hasCopy: catalogueController.miniApps.length > 0
  readonly property string copyDate: DateTimeFormat.dateAndTime( catalogueController.lastRead )

  Component.onCompleted: catalogueController.open()

  Connections
  {
    target: pluginController
    function onPluginsChanged() { catalogueController.refreshInstalled() }
  }

  Label
  {
    objectName: "catalogueReadLine"
    textFormat: Text.PlainText
    Layout.fillWidth: true
    Layout.leftMargin: 14
    Layout.rightMargin: 14
    wrapMode: Text.WordWrap
    visible: text.length > 0
    font.pointSize: theme.fontSizeCaption
    color: theme.textSecondaryColor
    text:
    {
      switch( catalogueController.readState )
      {
      case "reading":
        return catalogue_page.hasCopy ? "" : qsTr( "Reading the catalogue…" )
      case "unreachable":
        return catalogue_page.hasCopy
          ? qsTr( "The catalogue could not be read: this is the copy of %1." ).arg( catalogue_page.copyDate )
          : qsTr( "The catalogue could not be read. Check the Internet connection, then try again." )
      case "untrusted":
        return catalogue_page.hasCopy
          //: "Could not be trusted": not signed by BeeBEEP, or older than the one already read.
          ? qsTr( "The catalogue received could not be trusted and was not used: this is the copy of %1." ).arg( catalogue_page.copyDate )
          //: "Could not be trusted": not signed by BeeBEEP, or older than the one already read.
          : qsTr( "The catalogue received could not be trusted and was not used." )
      case "off":
        //: What is turned off is the catalogue of Mini Apps (or of emoji and sticker packs), not a person.
        return qsTr( "Turned off by your administrator." )
      default:
        return catalogue_page.hasCopy ? qsTr( "Last read: %1" ).arg( catalogue_page.copyDate ) : ""
      }
    }
  }

  ActionButton
  {
    objectName: "catalogueTryAgain"
    Layout.alignment: Qt.AlignHCenter
    visible: catalogueController.readState === "unreachable" || catalogueController.readState === "untrusted"
    text: qsTr( "Try again" )
    onClicked: catalogueController.open()
  }

  Label
  {
    objectName: "catalogueMiniAppsHeader"
    visible: catalogue_page.showsMiniApps
    Layout.fillWidth: true
    Layout.leftMargin: 14
    wrapMode: Text.WordWrap
    textFormat: Text.PlainText
    font.bold: true
    color: theme.textPrimaryColor
    text: qsTr( "Mini Apps" )
    Accessible.role: Accessible.Heading
    Accessible.name: text
  }

  SettingsSection
  {
    Layout.fillWidth: true
    visible: catalogue_page.showsMiniApps

    Repeater
    {
      model: catalogueController.miniApps
      delegate: entry_component
    }

    Label
    {
      property bool showDivider: false
      property bool firstInCard: false
      property bool dividerHooked: false
      objectName: "catalogueNoMiniApps"
      visible: catalogueController.miniApps.length === 0
      Layout.fillWidth: true
      Layout.margins: 14
      textFormat: Text.PlainText
      wrapMode: Text.WordWrap
      color: theme.textSecondaryColor
      text: qsTr( "Nothing to install here yet." )
    }
  }

  Label
  {
    objectName: "cataloguePacksHeader"
    Layout.fillWidth: true
    Layout.leftMargin: 14
    wrapMode: Text.WordWrap
    textFormat: Text.PlainText
    font.bold: true
    color: theme.textPrimaryColor
    text: qsTr( "Emoji and stickers" )
    Accessible.role: Accessible.Heading
    Accessible.name: text
  }

  SettingsSection
  {
    Layout.fillWidth: true

    Repeater
    {
      model: catalogueController.packs
      delegate: entry_component
    }

    Label
    {
      property bool showDivider: false
      property bool firstInCard: false
      property bool dividerHooked: false
      objectName: "catalogueNoPacks"
      visible: catalogueController.packs.length === 0
      Layout.fillWidth: true
      Layout.margins: 14
      textFormat: Text.PlainText
      wrapMode: Text.WordWrap
      color: theme.textSecondaryColor
      text: qsTr( "Nothing to install here yet." )
    }
  }

  Component
  {
    id: entry_component

    Item
    {
      id: entry_row

      required property var modelData
      required property int index
      property bool showDivider: true
      property bool firstInCard: false
      property bool dividerHooked: false

      readonly property bool isBusy: catalogueController.busyId === modelData.id
      readonly property bool isInstalled: modelData.installedVersion >= modelData.version
      readonly property bool isUpdate: modelData.installedVersion > 0 && !isInstalled
      readonly property string stateText: isInstalled ? qsTr( "Installed" ) : isUpdate ? qsTr( "Update available" ) : qsTr( "Not installed" )
      readonly property var lastResult: catalogueController.results[ modelData.id ] ?? ( {} )
      readonly property string resultText: lastResult.text ?? ""
      /** The last result says this Mini App has just been installed: one line is enough, its own. */
      readonly property bool justInstalled: lastResult.installed === true

      objectName: "catalogueEntry_" + modelData.id
      Layout.fillWidth: true
      implicitHeight: entry_column.implicitHeight + 24
      Accessible.role: Accessible.StaticText
      Accessible.name: qsTr( "%1, %2" ).arg( modelData.name ).arg( stateText )

      // Every second entry on a ground of its own, in place of a line between
      // them. **Deliberately the card's colour with a little of the text's**:
      // a step lighter in a dark theme, a step darker in a light one, whose
      // card may be white already, and right in a theme somebody made.
      Rectangle
      {
        objectName: "catalogueEntryGround"
        anchors.fill: parent
        visible: entry_row.index % 2 === 1
        color: Qt.tint( theme.surfaceColor, Qt.alpha( theme.textPrimaryColor, 0.05 ) )
        topLeftRadius: entry_row.firstInCard ? theme.cardRadius : 0
        topRightRadius: topLeftRadius
        bottomLeftRadius: entry_row.showDivider ? 0 : theme.cardRadius // the last of the card
        bottomRightRadius: bottomLeftRadius
      }

      ColumnLayout
      {
        id: entry_column
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        spacing: 6

        RowLayout
        {
          Layout.fillWidth: true
          spacing: 12

          // The same room with a picture or without one: nothing moves when it comes.
          Item
          {
            objectName: "catalogueEntryIcon"
            Layout.preferredWidth: 44
            Layout.preferredHeight: 44
            Layout.alignment: Qt.AlignVCenter

            Image
            {
              id: icon_image
              objectName: "catalogueEntryPicture"
              anchors.fill: parent
              visible: status === Image.Ready
              source: catalogueController.icons[ entry_row.modelData.id ] ?? ""
              sourceSize: Qt.size( 44 * Screen.devicePixelRatio, 44 * Screen.devicePixelRatio )
              fillMode: Image.PreserveAspectFit
              smooth: true
              Accessible.ignored: true
            }

            Rectangle
            {
              objectName: "catalogueEntryGlyph"
              anchors.fill: parent
              visible: !icon_image.visible
              radius: theme.iconTileRadius
              color: theme.accentSoftColor

              Icon
              {
                anchors.centerIn: parent
                name: "apps"
                size: 24
                color: theme.accentColor
                Accessible.ignored: true
              }
            }
          }

          PlainLabel
          {
            objectName: "catalogueEntryName"
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap
            font.bold: true
            color: theme.textPrimaryColor
            text: entry_row.modelData.name
            Accessible.ignored: true
          }
        }

        Label
        {
          Layout.fillWidth: true
          visible: text.length > 0
          textFormat: Text.PlainText
          wrapMode: Text.WordWrap
          text: entry_row.modelData.description
          color: theme.textSecondaryColor
        }

        Label
        {
          objectName: "catalogueEntryFacts"
          Layout.fillWidth: true
          textFormat: Text.PlainText
          wrapMode: Text.WordWrap
          font.pointSize: theme.fontSizeCaption
          color: theme.textSecondaryColor
          text:
          {
            let line = qsTr( "Version %1" ).arg( entry_row.modelData.version )
            line = qsTr( "%1 · %2" ).arg( line ).arg( FileSizeText.ofBytes( entry_row.modelData.sizeBytes ) )
            if( entry_row.modelData.license.length > 0 )
              line = qsTr( "%1 · %2" ).arg( line ).arg( qsTr( "Licence: %1" ).arg( entry_row.modelData.license ) )
            if( entry_row.modelData.author.length > 0 )
              line = qsTr( "%1 · %2" ).arg( qsTr( "By %1" ).arg( entry_row.modelData.author ) ).arg( line )
            return line
          }
        }

        ActionButton
        {
          objectName: "catalogueEntryAction"
          visible: !entry_row.isInstalled && !entry_row.isBusy
          //: A button: the verb.
          text: entry_row.isUpdate
            ? qsTr( "Update" )
            //: A button: the verb.
            : qsTr( "Install" )
          enabled: catalogueController.busyId.length === 0
          Accessible.name: entry_row.isUpdate
            ? qsTr( "Update %1 to version %2" ).arg( entry_row.modelData.name ).arg( entry_row.modelData.version )
            : qsTr( "Install %1" ).arg( entry_row.modelData.name )
          onClicked: catalogueController.install( entry_row.modelData.id )
        }

        CheckedLine
        {
          objectName: "catalogueEntryInstalled"
          visible: entry_row.isInstalled && !entry_row.isBusy && !entry_row.justInstalled
          Layout.fillWidth: true
          checked: true
          color: theme.textSecondaryColor
          text: qsTr( "Installed" )
          Accessible.ignored: true
        }

        RowLayout
        {
          visible: entry_row.isBusy
          Layout.fillWidth: true
          spacing: 12

          Label
          {
            Layout.fillWidth: true
            textFormat: Text.PlainText
            wrapMode: Text.WordWrap
            text: catalogueController.installing ? qsTr( "Installing…" ) : qsTr( "Downloading… %1%" ).arg( catalogueController.percent )
            Accessible.role: Accessible.StaticText
            Accessible.name: catalogueController.installing ? text : qsTr( "%1: downloading, %2%" ).arg( entry_row.modelData.name ).arg( catalogueController.percent )
          }

          ActionButton
          {
            objectName: "catalogueEntryCancel"
            visible: !catalogueController.installing
            text: qsTr( "Cancel" )
            Accessible.name: qsTr( "Cancel the download of %1" ).arg( entry_row.modelData.name )
            onClicked: catalogueController.cancel()
          }
        }

        CheckedLine
        {
          objectName: "catalogueEntryResult"
          Layout.fillWidth: true
          visible: text.length > 0
          checked: entry_row.justInstalled
          text: entry_row.resultText
        }
      }
    }
  }
}
