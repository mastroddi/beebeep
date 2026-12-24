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
import "../components/TextSizeText.js" as TextSizeText

// Settings > Appearance: the theme, the text size, and on a desktop the language. A row
// shows the current choice; its own page holds the choices.
SettingsPage
{
  id: appearance_page
  objectName: "settingsAppearance"
  title: qsTr( "Appearance" )

  // The words of Style, still to come: worded and translated before its code,
  // so every language has them on the day it lands. **Deliberately never
  // called until then**: a function, not a property, so no instance holds the
  // list; each word moves to where it is said.
  function styleRowWords()
  {
    return [
      //: The row under Theme: the installed styles, colors, corners and a chat background to draw BeeBEEP with. "Theme" is the light/dark mode.
      QT_TR_NOOP( "Style" ),
      //: The Style row's second line with no style on: BeeBEEP as it comes.
      QT_TR_NOOP( "BeeBEEP's own colors" )
    ]
  }

  // The Style screen's own words (StyleScreen.qml, still to come), in its own context.
  function styleScreenWords()
  {
    return [
      //: The Style screen's title. As on the Appearance row.
      QT_TRANSLATE_NOOP( "StyleScreen", "Style" ),
      //: The first row: BeeBEEP as it comes, no style turned on.
      QT_TRANSLATE_NOOP( "StyleScreen", "BeeBEEP's own colors" ),
      //: The first row's second line while no style is on.
      QT_TRANSLATE_NOOP( "StyleScreen", "In use: no style is turned on." ),
      //: What a style styles: it has colors for both the light and the dark look.
      QT_TRANSLATE_NOOP( "StyleScreen", "Light and dark" ),
      //: What a style styles: in the dark look BeeBEEP's own colors show.
      QT_TRANSLATE_NOOP( "StyleScreen", "Light only" ),
      //: What a style styles: in the light look BeeBEEP's own colors show.
      QT_TRANSLATE_NOOP( "StyleScreen", "Dark only" ),
      //: A style's author line: %1 the author's name. As in the catalogue.
      QT_TRANSLATE_NOOP( "StyleScreen", "By %1" ),
      //: The state of the style turned on: the style in use now.
      QT_TRANSLATE_NOOP( "StyleScreen", "On" ),
      //: A style's button while it is off: uses this style now, in place of any other.
      QT_TRANSLATE_NOOP( "StyleScreen", "Turn on" ),
      //: The name a screen reader says for Turn on: %1 the style's name.
      QT_TRANSLATE_NOOP( "StyleScreen", "Turn on %1" ),
      //: The button of the style that is on: back to BeeBEEP's own colors.
      QT_TRANSLATE_NOOP( "StyleScreen", "Turn off" ),
      //: The name a screen reader says for Turn off: %1 the style's name.
      QT_TRANSLATE_NOOP( "StyleScreen", "Turn off %1" ),
      //: A style's button: removes it, with no question.
      QT_TRANSLATE_NOOP( "StyleScreen", "Remove" ),
      //: The name a screen reader says for Remove: %1 the style's name.
      QT_TRANSLATE_NOOP( "StyleScreen", "Remove %1" ),
      //: A style card's name for a screen reader: %1 the style's name, %2 what it styles (then ", On" when it is on).
      QT_TRANSLATE_NOOP( "StyleScreen", "%1, %2" ),
      //: A style's card, greyed: the style's colors or background leave too little contrast.
      QT_TRANSLATE_NOOP( "StyleScreen", "Cannot be used: some of its text would be hard to read." ),
      //: A style's card, greyed: its files no longer valid.
      QT_TRANSLATE_NOOP( "StyleScreen", "Cannot be used: its files are damaged. Remove it and install it again." ),
      //: A style's card, greyed: made for a later BeeBEEP.
      QT_TRANSLATE_NOOP( "StyleScreen", "Cannot be used: it needs a newer BeeBEEP." ),
      //: Under the first row while no style is installed.
      QT_TRANSLATE_NOOP( "StyleScreen", "No styles installed yet." ),
      //: The link at the list's end: opens the catalogue at its Styles section.
      QT_TRANSLATE_NOOP( "StyleScreen", "More in the catalogue" )
    ]
  }

  function themeModeTitle( mode )
  {
    switch( mode )
    {
    //: Follows the light or dark setting of the device.
    case "System": return qsTr( "System" )
    case "Light": return qsTr( "Light" )
    case "Dark": return qsTr( "Dark" )
    default: return mode
    }
  }

  SettingsSection
  {
    Layout.fillWidth: true

    SettingsRow
    {
      iconName: "sun"
      title: qsTr( "Theme" )
      value: appearance_page.themeModeTitle( themeController.themeMode )
      navigates: true
      onClicked: appearance_page.StackView.view.push( Qt.resolvedUrl( "ThemeModeScreen.qml" ) )
    }

    SettingsRow
    {
      objectName: "textSizeRow"
      iconName: "text-size"
      //: The row that opens the choice of how large BeeBEEP writes.
      title: qsTr( "Text size" )
      value: TextSizeText.title( themeController.textSize )
      navigates: true
      onClicked: appearance_page.StackView.view.push( Qt.resolvedUrl( "TextSizeScreen.qml" ) )
    }

    // Desktop only: Android 13+ and iOS pick a per-app language in the
    // OS's own settings. Applied at the next start, never live -- the
    // subtitle says so once it differs.
    SettingsRow
    {
      visible: Qt.platform.os !== "android" && Qt.platform.os !== "ios"
      iconName: "globe"
      title: qsTr( "Language" )
      subtitle: languageListModel.restartRequired ? qsTr( "Restart %1 to apply" ).arg( Qt.application.name )
                                                  : languageListModel.currentNativeName
      navigates: true
      onClicked: appearance_page.StackView.view.push( Qt.resolvedUrl( "LanguageScreen.qml" ) )
    }

    // Off, the Users and Chats lists show each person's initials, never their photo; an administrator's rc may set it.
    SettingsRow
    {
      id: list_photos_row
      objectName: "listPhotosRow"
      iconName: "image"
      lockedByAdministrator: listPhotos.locked
      title: qsTr( "Show profile photos in the lists" )
      trailing: ToggleSwitch
      {
        objectName: "listPhotosSwitch"
        Accessible.name: list_photos_row.title // the row's title: the switch has no text of its own
        checked: listPhotos.shown
        onToggled: listPhotos.shown = checked
      }
    }

    // A computer's only: on a phone or a tablet the field is pulled.
    SettingsRow
    {
      id: always_show_search_row
      objectName: "alwaysShowSearchRow"
      visible: !formFactor.isTouch
      iconName: "search"
      title: qsTr( "Always show the search field" )
      subtitle: qsTr( "Over the lists of chats and users, where you can see it" )

      trailing: ToggleSwitch
      {
        objectName: "alwaysShowSearchSwitch"
        Accessible.name: always_show_search_row.title // the row's title: the switch has no text of its own
        checked: listSearch.alwaysShown
        onToggled: listSearch.alwaysShown = checked
      }
    }

    // The tip of the day: "No more tips" on the card turns this off, and
    // here it comes back on -- at a later start, never on the spot.
    SettingsRow
    {
      objectName: "tipsRow"
      iconName: "bulb"
      //: The switch for the tip card on top of the Chats list.
      title: qsTr( "Tips on the Chats list" )
      //: Its second line.
      subtitle: qsTr( "A short tip, at most once a day, when BeeBEEP starts." )
      trailing: ToggleSwitch
      {
        objectName: "tipsSwitch"
        Accessible.name: qsTr( "Tips on the Chats list" ) // the row's title: the switch has no text of its own
        checked: tipController.enabled
        onToggled: tipController.enabled = checked
      }
    }
    // Every tip, to read again: the card shows one a day and is gone once put away.
    SettingsRow
    {
      objectName: "allTipsRow"
      iconName: "info"
      //: The row opening the page of every tip.
      title: qsTr( "All tips" )
      //: Its second line.
      subtitle: qsTr( "To read again whenever you like" )
      navigates: true
      onClicked: appearance_page.StackView.view.push( Qt.resolvedUrl( "AllTipsScreen.qml" ) )
    }
  }

  // A computer's only: a phone and a tablet have no such icons.
  SettingsSection
  {
    objectName: "sideBarSection"
    Layout.fillWidth: true
    visible: !formFactor.isTouch
    //: The group of settings about the column of icons at the window's side.
    title: qsTr( "Side bar" )

    SettingsRow
    {
      id: archive_in_side_bar_row
      objectName: "archiveInSideBarRow"
      iconName: "archive"
      //: A switch: the Archive (the list of archived chats) has an icon in the column at the window's side, in place of its row in the list of chats.
      title: qsTr( "Archive in the side bar" )
      subtitle: qsTr( "When the window has room for it; otherwise in the list of chats" )
      trailing: ToggleSwitch
      {
        objectName: "archiveInSideBarSwitch"
        Accessible.name: archive_in_side_bar_row.title // the row's title: the switch has no text of its own
        checked: sideBar.archiveWanted
        onToggled: sideBar.archiveWanted = checked
      }
    }

    SettingsRow
    {
      id: beep_in_side_bar_row
      objectName: "beepInSideBarRow"
      iconName: "beep"
      //: A switch: BEEP, the chat with everyone online, has an icon in the column at the window's side, in place of its row in the list of chats.
      title: qsTr( "BEEP in the side bar" )
      subtitle: qsTr( "When the window has room for it; otherwise in the list of chats" )
      trailing: ToggleSwitch
      {
        objectName: "beepInSideBarSwitch"
        Accessible.name: beep_in_side_bar_row.title // the row's title: the switch has no text of its own
        checked: sideBar.beepWanted
        onToggled: sideBar.beepWanted = checked
      }
    }
  }
}
