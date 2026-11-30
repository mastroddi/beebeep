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

// Settings > Help, for when something goes wrong: the panic log, "Ask for
// help" (one file for a mail or a ticket) and, on a computer, the crash
// reports. The panic log's caption is static, not conditional: Core cannot
// say whether this run logs verbosely, only what is saved. The resource and
// data folders are Settings > Data's, with the rest of the person's data.
SettingsPage
{
  id: help_page
  objectName: "settingsHelp"
  title: qsTr( "Help" )

  /** A phone or a tablet: no folder to open. */
  readonly property bool isMobile: Qt.platform.os === "android" || Qt.platform.os === "ios"

  // The administrator's beebeep.rc is a 5.x one setting an option this
  // version does not use (LegacyRcNotice): said here while the file stays
  // so, whether or not the notice on top was closed. The notice's own
  // title, in its own context: one string, not a twin.
  SettingsSection
  {
    Layout.fillWidth: true
    visible: typeof legacyRcNotice !== "undefined" && legacyRcNotice.holdsUnusedOption

    SettingsRow
    {
      objectName: "settingsHelpLegacyRcRow"
      iconName: "info"
      title: qsTranslate( "Shell", "The configuration in beebeep.rc is not up to date" )
      //: Settings > Help, under "The configuration in beebeep.rc is not up to date": the log names each option of the file.
      subtitle: qsTr( "The log lists each option and whether it is used." )
    }
  }

  SettingsSection
  {
    Layout.fillWidth: true

    SettingsRow
    {
      iconName: "alert"
      //: 'Panic log' is the name of a log mode: keep it recognizable.
      title: qsTr( "Turn on panic log" )
      subtitle: qsTr( "Verbose logging for every category, including Qt's own: meant for troubleshooting one specific report. Only takes effect after %1 is closed and reopened." ).arg( Qt.application.name )
      trailing: ToggleSwitch
      {
        //: 'Panic log' is the name of a log mode: keep it recognizable.
        Accessible.name: qsTr( "Turn on panic log" ) // the row's title: the switch has no text of its own
        checked: appController.localPanicModeEnabled
        onToggled: appController.updatePanicMode( checked )
      }
    }
  }

  // Ask for help: one file the person attaches to a mail or a ticket themselves. Its sentence says what goes in before
  // anything is written; what follows the file (the folder, or a phone's share sheet) is the shell's, as the snackbar.
  SettingsSection
  {
    Layout.fillWidth: true

    SettingsRow
    {
      objectName: "askForHelpRow"
      iconName: "file"
      title: qsTr( "Ask for help" )
      subtitle: qsTr( "Makes a file to attach to a mail or a ticket. %1 sends nothing by itself." ).arg( Qt.application.name )
      navigates: true
      showsChevron: false
      enabled: !supportController.busy
      onClicked: support_dialog.open()
    }

    SettingsRow
    {
      objectName: "crashReportsRow"
      visible: !help_page.isMobile // a phone keeps no marker, so it has no reports
      iconName: "alert"
      title: "Crash report" // the same in every language
      navigates: true
      onClicked: help_page.StackView.view.push( Qt.resolvedUrl( "CrashReportScreen.qml" ) )
    }
  }

  ConfirmDialog
  {
    id: support_dialog
    objectName: "supportFileDialog"
    anchors.centerIn: Overlay.overlay
    width: Math.min( help_page.width * 0.9, 320 )
    heading: qsTr( "Ask for help" )
    actions: ConfirmAction
    {
      icon.name: "file"
      text: qsTr( "Make the file" )
      accessibleName: qsTr( "Make the file to ask for help" )
      onTriggered: supportController.makeFile()
    }

    PlainLabel
    {
      objectName: "supportFileDialogText"
      // availableWidth, not parent.width -- GroupDetailScreen.qml's leave_group_dialog says why.
      width: support_dialog.availableWidth
      wrapMode: Text.WordWrap
      //: %1 is the application's name.
      text: qsTr( "The file holds %1's version, your system, the log of the last days, your settings without any password, and what %1 sees of the network, including the names of the people on it." ).arg( Qt.application.name )
    }
  }
}
