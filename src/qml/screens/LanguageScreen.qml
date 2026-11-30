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

// The language of the next start, pushed from SettingsAppearanceScreen.qml's
// "Language" row (desktop only; Android 13+ and iOS use the OS's own
// per-app language picker). Built like ThemeModeScreen.qml, but
// **deliberately not applied live**: the choice is persisted by
// languageListModel (Language/Locale) and takes effect at the next
// start -- C++ tr() strings cannot retranslate, and a half-translated
// screen is worse than a restart note. Below the list, the translations
// folder: a .qm file there wins over the bundled one, so a translator
// can try their own work without building BeeBEEP.
Item
{
  id: language_screen

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "Language" )
      onBackRequested: language_screen.StackView.view.back()
    }

    Flickable
    {
      Layout.fillWidth: true
      Layout.fillHeight: true
      contentWidth: width
      contentHeight: content_column.implicitHeight + 32
      clip: true

      ColumnLayout
      {
        id: content_column
        // At most its stack's readable width, centred: cards do not stretch across a wide window.
        width: Math.min( parent.width - 32, language_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 16
        spacing: 14

        PlainLabel
        {
          Layout.fillWidth: true
          visible: languageListModel.restartRequired
          text: qsTr( "Restart %1 to apply the change." ).arg( Qt.application.name )
          wrapMode: Text.WordWrap
          font.weight: Font.DemiBold
          color: theme.accentColor
        }

        SettingsSection
        {
          Layout.fillWidth: true

          ChoiceRow
          {
            title: qsTr( "Follow the system language" )
            description: qsTr( "The language the device is set to, when %1 has it; English otherwise." ).arg( Qt.application.name )
            isDefault: true
            checked: languageListModel.selectedLocale.length === 0
            onClicked: languageListModel.selectedLocale = ""
          }

          Repeater
          {
            model: languageListModel

            delegate: ChoiceRow
            {
              // The locale role through model: a ChoiceRow is a Control,
              // whose own `locale` property a role of that name cannot replace.
              required property var model
              required property string nativeName
              required property string englishName
              required property bool isCurrent

              title: nativeName
              description: isCurrent ? qsTr( "%1 · in use" ).arg( englishName ) : englishName
              checked: languageListModel.selectedLocale === model.locale
              onClicked: languageListModel.selectedLocale = model.locale
            }
          }
        }

        SettingsSection
        {
          Layout.fillWidth: true
          title: qsTr( "Translations folder" )

          SettingsRow
          {
            iconName: "file"
            title: languageListModel.translationsFolder
            subtitle: qsTr( "A translation file put here, such as beebeep_de.qm, is used instead of the one included in %1, from the next start." ).arg( Qt.application.name )
          }

          SettingsRow
          {
            visible: languageListModel.translationSource.length > 0
            title: qsTr( "In use now" )
            subtitle: languageListModel.translationSource.startsWith( ":/" )
              ? qsTr( "The translation included in %1" ).arg( Qt.application.name )
              : languageListModel.translationSource
          }

          SettingsRow
          {
            title: qsTr( "Open folder" )
            navigates: true
            onClicked: languageListModel.openTranslationsFolder()
          }

          SettingsRow
          {
            title: qsTr( "Change..." )
            navigates: true
            onClicked: translations_folder_dialog.open()
          }

          SettingsRow
          {
            visible: !languageListModel.translationsFolderIsDefault
            title: qsTr( "Use the default folder" )
            navigates: true
            onClicked: languageListModel.resetTranslationsFolder()
          }
        }
      }
    }
  }

  FolderDialog
  {
    id: translations_folder_dialog
    title: qsTr( "Choose the translations folder" )
    currentFolder: languageListModel.translationsFolderUrl
    onAccepted: languageListModel.setTranslationsFolder( selectedFolder )
  }
}
