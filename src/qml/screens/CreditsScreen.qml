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

// "About BeeBEEP", the last section of SettingsScreen.qml itself: the
// bee, the name, the version, who makes it, where to find it. App-level
// facts only -- the local user's own identity is MyProfileScreen.qml's
// business, a different concept. The version and the domain come from
// the application object itself (Qt.application.version /
// Qt.application.domain), never retyped here.
Item
{
  id: credits_screen
  objectName: "creditsScreen" // Shell.showAbout() finds it at the right column's root

  /** "end": the page scrolled to its last line, the credit -- the console's gui_show, for the screenshots. */
  property string scrolledTo
  onScrolledToChanged: if( scrolledTo === "end" ) scroll_timer.start()

  // Set as the page is pushed, before its first layout: applied once it has slid in.
  Timer
  {
    id: scroll_timer
    interval: 300
    onTriggered: credits_flickable.contentY = Math.max( 0, credits_flickable.contentHeight - credits_flickable.height )
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      hidesBackBesideList: true // the About section itself
      title: qsTr( "About %1" ).arg( Qt.application.name )
      onBackRequested: credits_screen.StackView.view.back()
    }

    Flickable
    {
      id: credits_flickable
      Layout.fillWidth: true
      Layout.fillHeight: true
      contentWidth: width
      contentHeight: content_column.implicitHeight + 64
      clip: true

      ColumnLayout
      {
        id: content_column
        // At most its stack's readable width, centred: cards do not stretch across a wide window.
        width: Math.min( parent.width - 32, credits_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 32
        spacing: 8

        Image
        {
          Layout.alignment: Qt.AlignHCenter
          Layout.preferredWidth: 112
          Layout.preferredHeight: 112
          source: theme.dark ? "qrc:/icons/beebeep-dark.svg" : "qrc:/icons/beebeep.svg"
          sourceSize: Qt.size( 112 * Screen.devicePixelRatio, 112 * Screen.devicePixelRatio )
          fillMode: Image.PreserveAspectFit
        }

        // The name and the version fill the column and wrap, centred: a
        // label at its own width would widen the whole column past the
        // window at a large text size.
        PlainLabel
        {
          Layout.fillWidth: true
          Layout.topMargin: 8
          horizontalAlignment: Text.AlignHCenter
          wrapMode: Text.Wrap
          text: Qt.application.name
          font.pointSize: theme.fontSizeTitle
          font.bold: true
          color: theme.textPrimaryColor
        }

        // The version copied by a tap on its line or on the copy icon beside
        // it, so a person reporting a bug pastes the exact build: "Copied"
        // shows on the icon, as on every copied value. **Deliberately the
        // icon as the one control** a keyboard and a screen reader reach:
        // the line's tap is the finger's shortcut to the same press.
        RowLayout
        {
          Layout.alignment: Qt.AlignHCenter
          Layout.fillWidth: false // a layout fills by default: the line and its icon at their own width, centred
          Layout.maximumWidth: content_column.width
          spacing: 0

          PlainLabel
          {
            id: version_label
            objectName: "creditsVersionLabel"
            // Its own width, the icon right after it; wrapped, centred, at a large text size.
            Layout.preferredWidth: Math.min( implicitWidth, content_column.width - version_copy_button.implicitWidth )
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: qsTr( "Version %1" ).arg( Qt.application.version )
            color: theme.textSecondaryColor

            TapHandler
            {
              onTapped: version_copy_button.copy()
            }
            HoverHandler
            {
              cursorShape: Qt.PointingHandCursor
            }
          }

          CopyButton
          {
            id: version_copy_button
            objectName: "creditsVersionCopyButton"
            Layout.alignment: Qt.AlignVCenter
            value: Qt.application.version
            valueName: version_label.text
          }
        }

        // A newer version known this run, "Not now" or not: the place to
        // find it again once the bar on top is dismissed.
        SettingsSection
        {
          Layout.fillWidth: true
          Layout.topMargin: 16
          visible: appController.newerVersion.length > 0

          SettingsRow
          {
            objectName: "creditsNewerVersionRow"
            iconName: "info"
            title: qsTr( "BeeBEEP %1 is available" ).arg( appController.newerVersion )

            trailing: ActionButton
            {
              objectName: "creditsNewerVersionDownload"
              kind: "filled"
              text: qsTr( "Download" )
              onClicked: Qt.openUrlExternally( appController.newerVersionPage ) // own: the release page this build names
            }
          }
        }

        Label
        {
          textFormat: Text.PlainText
          Layout.fillWidth: true
          Layout.topMargin: 8
          horizontalAlignment: Text.AlignHCenter
          wrapMode: Text.WordWrap
          text: qsTr( "Offline-first, serverless, peer-to-peer secure messenger for your own network." )
          color: theme.textPrimaryColor
        }

        SettingsSection
        {
          Layout.fillWidth: true
          Layout.topMargin: 24

          SettingsRow
          {
            iconName: "user"
            title: qsTr( "Developed by" )
            value: "Marco Mastroddi"
          }

          // How the code was made, said plainly beside who made it, and
          // nothing on the assistant's behalf.
          SettingsRow
          {
            objectName: "creditsAssistantRow"
            iconName: "code"
            //: The About screen's row under "Developed by": who the code was written with, "Claude (Anthropic)".
            title: qsTr( "With" )
            value: "Claude (Anthropic)"
          }

          SettingsRow
          {
            iconName: "wifi"
            title: qsTr( "Website" )
            value: Qt.application.domain
            navigates: true
            onClicked: Qt.openUrlExternally( "https://www." + Qt.application.domain ) // own: BeeBEEP's own site
          }
        }

        // Who translated what, truthfully: the native languages, the
        // ones the BeeBEEP team translated and nobody reviewed yet, and
        // the reviewers' names once someone has -- then where to help.
        SettingsSection
        {
          Layout.fillWidth: true
          Layout.topMargin: 16
          title: qsTr( "Translations" )

          Repeater
          {
            model: languageListModel

            delegate: SettingsRow
            {
              required property string nativeName
              required property string englishName
              required property string status
              required property var credits

              title: nativeName === englishName ? nativeName : qsTr( "%1 (%2)" ).arg( nativeName ).arg( englishName )
              //: Written by native speakers (English and Italian).
              subtitle: status === "native" ? qsTr( "Native" )
                //: %1 is the names of the people who reviewed the translation.
                : status === "reviewed" ? qsTr( "Reviewed by %1" ).arg( credits.join( ", " ) )
                //: %1 is the name of the app.
                : qsTr( "Translated by the %1 team: help us review it" ).arg( Qt.application.name )
            }
          }

          SettingsRow
          {
            iconName: "globe"
            title: qsTr( "Help translate" )
            value: Qt.application.domain + "/language"
            navigates: true
            onClicked: Qt.openUrlExternally( "https://www." + Qt.application.domain + "/language" ) // own: BeeBEEP's own site
          }
        }

        // ThirdPartyComponents (src/ui/ThirdPartyComponents.h): runtime
        // versions where they can differ from the build's, each row opening
        // LicenseScreen.qml with the component's full license text.
        SettingsSection
        {
          Layout.fillWidth: true
          Layout.topMargin: 16
          title: qsTr( "Third-party software" )

          Repeater
          {
            model: thirdPartyComponents

            delegate: SettingsRow
            {
              title: modelData.version.length > 0 ? modelData.name + " " + modelData.version : modelData.name
              subtitle: modelData.license
              navigates: true
              onClicked: credits_screen.StackView.view.push( Qt.resolvedUrl( "LicenseScreen.qml" ), { component: modelData } )
            }
          }
        }

        // BeeBEEP's own line. The years count from the build's own date,
        // never the system clock; a build with no date has no number to
        // give, so no line.
        PlainLabel
        {
          objectName: "creditsYearsLine"
          Layout.fillWidth: true
          Layout.topMargin: 16
          visible: appController.yearsOfBeebeep > 0
          horizontalAlignment: Text.AlignHCenter
          wrapMode: Text.WordWrap
          text: qsTr( "BeeBEEP, by your side for %n years.", "", appController.yearsOfBeebeep )
          font.pointSize: theme.fontSizeCaption
          color: theme.textSecondaryColor
        }
      }
    }
  }
}
