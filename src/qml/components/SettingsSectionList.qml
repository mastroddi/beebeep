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
import QtQuick.Layouts

// Settings' sections in their three cards, the one list two screens show:
// the Settings tab's own list (SettingsScreen.qml, a computer or a tablet)
// and a phone's You tab under the identity row (YouScreen.qml), as
// WhatsApp's "You" lists Account, Privacy, Chats... -- one component, so
// the two can never differ. Three untitled cards: what is the person's own
// (General first, Preferences, Privacy, Notifications, Audio, Appearance,
// Emoji and stickers), what is the network's (Network, Security, Data,
// Automation, Help), and About alone.
//
// A section is absent where it has nothing to show: General on iOS (its
// rows are a computer's -- start at login, the tray, shortcuts, Quit -- and
// Android's running in the background, runInBackground.available), Audio on
// a phone (the system routes the voice: audioDevices.supported), Automation
// where no other program can open the console's socket
// (consoleController.available).
ColumnLayout
{
  id: section_list

  /** Beside the opened section (a split Settings on a wide window): no chevrons, the open row lit instead. */
  property bool besideDetail: false
  /** The objectName of the section open beside the list, "" for none. */
  property string openSection: ""

  /** A section's row chosen: its page, a resolved url. */
  signal sectionChosen( url page )

  readonly property CatalogueScope catalogueScope: CatalogueScope {}
  readonly property bool isDesktop: Qt.platform.os !== "android" && Qt.platform.os !== "ios"

  // The sections, in their three cards: key (the page's objectName), icon, title, an optional second line, page, shown here.
  readonly property var groups: [
    [ { key: "settingsGeneral", icon: "app-window", title: qsTr( "General" ), page: "SettingsGeneralScreen.qml",
        shown: section_list.isDesktop || runInBackground.available },
      { key: "settingsPreferences", icon: "settings", title: qsTr( "Preferences" ), page: "SettingsPreferencesScreen.qml", shown: true },
      { key: "settingsPrivacy", icon: "eye", title: qsTr( "Privacy" ), page: "SettingsPrivacyScreen.qml", shown: true },
      { key: "settingsNotifications", icon: "bell", title: qsTr( "Notifications" ), page: "SettingsNotificationsScreen.qml", shown: true },
      { key: "settingsAudio", icon: "volume", title: qsTr( "Audio" ), page: "SettingsAudioScreen.qml", shown: audioDevices.supported },
      { key: "settingsAppearance", icon: "sun", title: qsTr( "Appearance" ), page: "SettingsAppearanceScreen.qml", shown: true },
      { key: "emojiStickersScreen", icon: "smile", title: qsTr( "Emoji and stickers" ),
        // Until the catalogue holds a pack the page has the large emoji alone, said with its own row's words.
        subtitle: section_list.catalogueScope.offersPacks ? qsTr( "Large emoji, animations and sticker packs" ) : qsTranslate( "EmojiStickersScreen", "Large emoji" ),
        page: "EmojiStickersScreen.qml", shown: true } ],
    [ { key: "settingsOffice", icon: "briefcase", title: qsTr( "Office" ), subtitle: qsTr( "Network password and circles" ), page: "SettingsOfficeScreen.qml", shown: true },
      { key: "settingsNetwork", icon: "wifi", title: qsTr( "Network" ), page: "SettingsNetworkScreen.qml", shown: true },
      { key: "settingsSecurity", icon: "shield", title: qsTr( "Security" ), page: "SettingsSecurityScreen.qml", shown: true },
      { key: "settingsData", icon: "folder", title: qsTr( "Data" ), page: "SettingsDataScreen.qml", shown: true },
      { key: "consoleSettingsScreen", icon: "transfer", title: qsTr( "Automation" ), page: "ConsoleSettingsScreen.qml", shown: consoleController.available },
      { key: "settingsHelp", icon: "help", title: qsTr( "Help" ), page: "SettingsHelpScreen.qml", shown: true } ],
    [ { key: "creditsScreen", icon: "info", title: qsTr( "About %1" ).arg( Qt.application.name ), page: "CreditsScreen.qml", shown: true } ]
  ]

  spacing: 18

  Repeater
  {
    model: section_list.groups

    delegate: SettingsSection
    {
      id: group_card
      required property var modelData
      Layout.fillWidth: true

      Repeater
      {
        model: group_card.modelData

        delegate: SettingsRow
        {
          required property var modelData
          objectName: modelData.key + "Row"
          visible: modelData.shown
          iconName: modelData.icon
          title: modelData.title
          subtitle: modelData.subtitle !== undefined ? modelData.subtitle : ""
          navigates: true
          showsChevron: !section_list.besideDetail
          selected: section_list.openSection === modelData.key
          onClicked: section_list.sectionChosen( Qt.resolvedUrl( "../screens/" + modelData.page ) )
        }
      }
    }
  }
}
