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

// Settings > Preferences: what this person accepts -- "Chat with
// Everyone", file transfers (and the size that downloads by itself, and
// where received files go, on a desktop), voice messages -- and the games
// and tools; the microphone and the speaker are Settings > Audio's. Every switch applies at once.
SettingsPage
{
  id: preferences_page
  objectName: "settingsPreferences"
  title: qsTr( "Preferences" )

  readonly property bool isDesktop: Qt.platform.os !== "android" && Qt.platform.os !== "ios"

  SettingsSection
  {
    Layout.fillWidth: true

    SettingsRow
    {
      iconName: "users"
      objectName: "settingsJoinRoomRow"
      //: %1 is the room's name as the Chats list shows it, "BEEP (Everyone)".
      title: qsTr( "Join \"%1\"" ).arg( appController.defaultChatTitleWithAudience )
      //: Under the option 'Join "BEEP (Everyone)"': what that chat is, and what turning the option off does.
      subtitle: qsTr( "The chat with everyone online. Turn it off and it disappears from your chats." )
      trailing: ToggleSwitch
      {
        id: participates_switch
        Accessible.name: qsTr( "Join \"%1\"" ).arg( appController.defaultChatTitleWithAudience ) // the row's title: the switch has no text of its own
        checked: appController.localParticipatesInDefaultChat
        onToggled: appController.updatePreferences( checked, file_transfers_switch.checked, voice_messages_switch.checked )
      }
    }

    SettingsRow
    {
      iconName: "file"
      title: qsTr( "Accept file transfers" )
      trailing: ToggleSwitch
      {
        id: file_transfers_switch
        Accessible.name: qsTr( "Accept file transfers" ) // the row's title: the switch has no text of its own
        checked: appController.localAcceptsFileTransfers
        onToggled: appController.updatePreferences( participates_switch.checked, checked, voice_messages_switch.checked )
      }
    }

    // The administrator's file types (beebeep.rc), both ways: shown, never
    // changed here -- a static row, its name its title and its value.
    SettingsRow
    {
      objectName: "settingsAllowedFileTypesRow"
      iconName: "file"
      title: qsTr( "Allowed file types" )
      lockedByAdministrator: fileTransferController.fileTypesRestricted()
      //: Settings > Preferences, "Allowed file types": every file type is allowed.
      value: fileTransferController.allowedFileTypes().length > 0 ? fileTransferController.allowedFileTypes() : qsTr( "All" )
    }

    // A contact's file downloads by itself up to this size
    // (AutoDownloadScreen.qml). Only meaningful while files are
    // accepted at all, so it greys out with the switch above rather
    // than disappearing.
    SettingsRow
    {
      iconName: "arrow-down"
      enabled: file_transfers_switch.checked
      title: qsTr( "Download automatically" )
      subtitle: appController.autoAcceptMaxSizeMiB === 0
        ? qsTr( "From your contacts, any size" )
        : qsTr( "From your contacts, up to %1 MB" ).arg( appController.autoAcceptMaxSizeMiB )
      navigates: true
      onClicked: preferences_page.StackView.view.push( Qt.resolvedUrl( "AutoDownloadScreen.qml" ) )
    }

    // Where received files go: desktop only -- the mobile apps keep
    // their own documents area. The folder picker opens straight
    // from the row; a chosen folder offers the way back to the
    // system one.
    SettingsRow
    {
      visible: preferences_page.isDesktop
      iconName: "file"
      title: qsTr( "Download folder" )
      subtitle: appController.downloadFolder
      navigates: true
      onClicked: download_folder_dialog.open()
    }

    SettingsRow
    {
      visible: preferences_page.isDesktop && !appController.downloadFolderIsDefault
      title: qsTr( "Use the system Downloads folder" )
      navigates: true
      onClicked: appController.resetDownloadFolder()
    }

    // A picture a recipient cannot read (an iPhone's HEIC to an Android)
    // goes as WebP: on unless the person says no. On every system, never a
    // dead switch: it governs every type, whatever this device reads.
    SettingsRow
    {
      objectName: "settingsConvertPicturesRow"
      iconName: "image"
      title: qsTr( "Convert pictures others cannot open" )
      subtitle: qsTr( "Sent as WebP to a device that cannot show them, such as an iPhone photo to Android" )
      trailing: ToggleSwitch
      {
        objectName: "convertPicturesSwitch"
        checked: fileTransferController.convertUnreadablePictures
        onToggled: fileTransferController.convertUnreadablePictures = checked
        Accessible.name: qsTr( "Convert pictures others cannot open" )
      }
    }

    // Where the composer's screenshots go: kept in the person's own
    // Pictures, or a temporary folder emptied the day after. Desktop
    // only, as the screenshot itself.
    SettingsRow
    {
      objectName: "settingsKeepScreenshotsRow"
      visible: screenshotTaker.available
      iconName: "camera"
      title: qsTr( "Keep my screenshots" )
      subtitle: screenshotTaker.keepInPictures
        //: %1 the folder, Pictures/BeeBEEP in the system's own words.
        ? qsTr( "In %1" ).arg( screenshotTaker.picturesFolder )
        : qsTr( "Deleted the day after they are taken" )
      trailing: ToggleSwitch
      {
        objectName: "keepScreenshotsSwitch"
        checked: screenshotTaker.keepInPictures
        onToggled: screenshotTaker.keepInPictures = checked
        Accessible.name: qsTr( "Keep my screenshots" )
      }
    }

    // An administrator's rc may set it ([Chat] VoiceMessages): the row then shows the mark.
    SettingsRow
    {
      objectName: "voiceMessagesRow"
      iconName: "mic"
      lockedByAdministrator: appController.voiceMessagesLocked
      title: qsTr( "Accept voice messages" )
      trailing: ToggleSwitch
      {
        id: voice_messages_switch
        objectName: "voiceMessagesSwitch"
        Accessible.name: qsTr( "Accept voice messages" ) // the row's title: the switch has no text of its own
        checked: appController.localAcceptsVoiceMessages
        onToggled: appController.updatePreferences( participates_switch.checked, file_transfers_switch.checked, checked )
      }
    }
  }

  FolderDialog
  {
    id: download_folder_dialog
    title: qsTr( "Choose where received files go" )
    currentFolder: appController.downloadFolderUrl
    onAccepted: appController.setDownloadFolder( selectedFolder )
  }
}
