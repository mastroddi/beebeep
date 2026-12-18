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

// The local user's own profile-editing screen: every editable UserProfile
// field and the avatar -- the same appController.updateProfile()/
// updateAvatar() invokables FirstRunScreen.qml uses for the one-time
// review, reached here again for any later edit. Pushed onto Shell.qml's
// StackView from MyProfileScreen.qml's "Edit" action.
//
// Identity fields only -- the three UserPreferences toggles and the
// network password are Settings' (a tab of its own in Shell.qml), more
// than belongs on a profile-editing screen. See its Network page
// (SettingsNetworkScreen.qml) for why its toggles apply instantly instead
// of following this screen's own save-on-leave shape.
//
// **No explicit "Save" button**: leaving the screen saves, however it is
// left, once (saveOnLeaving()): the back button saves before it pops, at
// once, so the screen opened again a moment later reads the saved
// values; the Shell going away saves on Component.onDestruction, as
// SettingsNetworkScreen's network password does. A tab chosen leaves the screen
// alive in its tab, as it was: that saves too (what is typed so far),
// without leaving. Not while a recovery screen
// replaces the Shell (a database or an identity that failed): nothing is
// written into a Core that is failing. A layout change that keeps the
// screen is no leaving and saves nothing. saveIfChanged() always calls
// updateProfile() unconditionally, but it is safe/no-op internally when
// nothing actually changed (Core::updateLocalProfile()'s own
// comparison), so this never re-announces the profile to online peers on
// a visit that changed nothing. **"Restore"** discards every in-progress
// edit by reloading straight from appController again -- the one way to
// back out of an unwanted change, since leaving the screen always saves.
//
// **An asterisk on every field only the Contacts receive, one note for
// them all**: which fields is appController.contactsOnlyProfileFields,
// read from the payloads that carry them (ProfileSharing), never listed
// here. Shown only while Privacy/ShareProfileWith is ContactsOnly and
// following it live: shared with everyone, the note would lie.
Item
{
  id: home_screen

  property string selectedColorHex: ""
  readonly property var contactsOnlyFields: appController.contactsOnlyProfileFields // CONSTANT: converted once
  readonly property bool marksContactsOnly: appController.profileShareContactsOnly && contactsOnlyFields.length > 0

  /** True when key's field (a console key, e.g. "email") is marked "only your contacts see this" right now. */
  function contactsOnly( key )
  {
    return home_screen.marksContactsOnly && home_screen.contactsOnlyFields.indexOf( key ) >= 0
  }

  // Fields are seeded from appController once, not continuously re-bound:
  // a two-way binding straight to appController.localDisplayName would
  // silently discard in-progress edits every time localIdentityChanged()
  // fires (e.g. right after saveIfChanged() itself), fighting the user's
  // own typing. Also what "Ripristina" calls to discard every in-progress
  // edit back to how the screen looked on open/last save.
  function loadFromController()
  {
    home_screen.loadedDisplayName = appController.localDisplayName
    display_name_row.text = home_screen.loadedDisplayName
    first_name_row.text = appController.localFirstName
    last_name_row.text = appController.localLastName
    email_row.text = appController.localEmail
    phone_number_row.text = appController.localPhoneNumber
    location_row.text = appController.localLocation
    info_row.text = appController.localInfo
    birth_date_row.load( appController.localBirthDate )
    home_screen.selectedColorHex = appController.localColorHex
  }

  property bool savedOnLeaving: false

  // The display name as the page showed it when it opened. Left so, it is not sent back: the domain's name may have
  // come meanwhile, and the old one would be taken for the person's choice.
  property string loadedDisplayName: ""

  // Once, however the screen is left -- see this file's header comment.
  function saveOnLeaving()
  {
    if( home_screen.savedOnLeaving || appController.databaseOpenFailure !== "" || appController.identityUnavailable )
      return
    home_screen.savedOnLeaving = true
    home_screen.saveIfChanged()
  }

  // Called by saveOnLeaving() -- see this file's own header comment for why
  // calling it unconditionally is safe.
  function saveIfChanged()
  {
    // A display name the rules refuse (appController.nameProblem(), shown
    // under the field) keeps the saved one, so the other fields are still
    // saved -- leaving never blocks, there is no Save button to disable.
    // A birth date never touched keeps the saved one: a saved date the
    // picker cannot show (an import's 1850) is kept until another is
    // chosen (DateFieldRow.qml), and updateProfile() checks the date again.
    {
      appController.updateProfile(
        display_name_row.errorText.length === 0 && display_name_row.text !== home_screen.loadedDisplayName ? display_name_row.text : appController.localDisplayName,
        first_name_row.text,
        last_name_row.text,
        email_row.text,
        phone_number_row.text,
        location_row.text,
        info_row.text,
        home_screen.selectedColorHex,
        birth_date_row.touched ? birth_date_row.isoText : appController.localBirthDate
      )
    }
  }

  Component.onCompleted: home_screen.loadFromController()
  Component.onDestruction: home_screen.saveOnLeaving()

  // Another tab shown: what is typed so far is saved, the screen stays open.
  Connections
  {
    target: home_screen.StackView.view
    function onShownChanged()
    {
      if( !home_screen.StackView.view.shown && !home_screen.savedOnLeaving && appController.databaseOpenFailure === "" && !appController.identityUnavailable )
        home_screen.saveIfChanged()
    }
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "Edit profile" )
      onBackRequested:
      {
        home_screen.saveOnLeaving() // now, not after the pop's transition
        home_screen.StackView.view.back()
      }
    }

    Flickable
    {
      Layout.fillWidth: true
      Layout.fillHeight: true
      contentWidth: width
      contentHeight: content_column.implicitHeight + 40
      clip: true

      ColumnLayout
      {
        id: content_column
        // At most its stack's readable width, centred: cards do not stretch across a wide window.
        width: Math.min( parent.width - 32, home_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 20
        spacing: 18

        AvatarPicker
        {
          Layout.alignment: Qt.AlignHCenter
          colorHex: home_screen.selectedColorHex
          displayName: display_name_row.text // the letters follow the name as it is typed
          opensColorPicker: true
          onColorPickerRequested: home_screen.StackView.view.push(
            Qt.resolvedUrl( "ColorSelectorScreen.qml" ),
            {
              currentColorHex: home_screen.selectedColorHex,
              onColorPicked: function( hex ) { home_screen.selectedColorHex = hex }
            } )
        }

        SettingsSection
        {
          Layout.fillWidth: true
          title: qsTr( "Identity" )

          // enter: nothing: the profile is saved on leaving the page
          FieldRow
          {
            id: display_name_row
            objectName: "profileDisplayNameRow"
            label: qsTr( "Display name" )
            mandatory: !field.readOnly // the administrator's name is no one's to fill
            marked: home_screen.contactsOnly( "displayName" )
            field.readOnly: appController.displayNameLocked
            errorText: appController.displayNameLocked ? "" : appController.nameProblem( text )
          }
          // The administrator's rc sets the name: said under it, read with it.
          PlainLabel
          {
            objectName: "profileDisplayNameLockedLine"
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            visible: appController.displayNameLocked
            wrapMode: Text.Wrap
            color: theme.textSecondaryColor
            text: qsTr( "Your name is set by your administrator." )
            Accessible.role: Accessible.StaticText
            Accessible.name: text
          }
          // With the first and last name as the name: in which order, the administrator's.
          // enter: nothing: read-only, the order is the administrator's
          FieldRow
          {
            objectName: "profileNameOrderRow"
            visible: appController.displayNameSource === "fullname"
            label: qsTr( "Name order" )
            field.readOnly: true
            text: appController.fullNameOrder === "lastFirst" ? qsTr( "Last First" ) : qsTr( "First Last" )
          }
          // enter: nothing: the profile is saved on leaving the page
          FieldRow { id: first_name_row; label: qsTr( "First name" ); marked: home_screen.contactsOnly( "firstName" ); maximumLength: appController.maxFirstNameLength }
          // enter: nothing: the profile is saved on leaving the page
          FieldRow { id: last_name_row; label: qsTr( "Last name" ); marked: home_screen.contactsOnly( "lastName" ); maximumLength: appController.maxLastNameLength }
          DateFieldRow
          {
            id: birth_date_row
            label: qsTr( "Birth date" )
            marked: home_screen.contactsOnly( "birthDate" )
            dateText: appController.birthDateText( isoText )
            locale: appController.languageLocale // the months in BeeBEEP's language, as dateText
            earliestDate: appController.earliestBirthDate
            latestDate: appController.today()
            // Today again on every open: a screen left open past midnight, or a clock put back, must not offer a day updateProfile() refuses.
            onPickerOpening: latestDate = appController.today()
            // Opened on no date: 1 January, thirty years back -- a start, not a date chosen until Done.
            startDate: ( parseInt( latestDate.slice( 0, 4 ), 10 ) - 30 ) + "-01-01"
          }
        }

        SettingsSection
        {
          Layout.fillWidth: true
          title: qsTr( "Contact" )

          // enter: nothing: the profile is saved on leaving the page
          FieldRow { id: email_row; label: qsTr( "Email" ); marked: home_screen.contactsOnly( "email" ); maximumLength: appController.maxEmailLength }
          // enter: nothing: the profile is saved on leaving the page
          FieldRow { id: phone_number_row; label: qsTr( "Phone number" ); marked: home_screen.contactsOnly( "phoneNumber" ); maximumLength: appController.maxPhoneNumberLength }
          //: A profile field: the place where the person is, not the phone's Location setting.
          // enter: nothing: the profile is saved on leaving the page
          FieldRow { id: location_row; label: qsTr( "Location" ); marked: home_screen.contactsOnly( "location" ); maximumLength: appController.maxLocationLength }
          // enter: nothing: the profile is saved on leaving the page
          FieldRow { id: info_row; label: qsTr( "Info" ); marked: home_screen.contactsOnly( "info" ); maximumLength: appController.maxInfoLength }
        }

        // The legend of FieldRow's contacts icon: the same icon, then what it means.
        RowLayout
        {
          Layout.fillWidth: true
          Layout.leftMargin: 14
          Layout.rightMargin: 14
          visible: home_screen.marksContactsOnly
          spacing: 6

          Icon
          {
            objectName: "contactsOnlyNoteIcon"
            name: "users"
            size: Math.round( contacts_only_note.font.pixelSize * 1.15 )
            color: theme.textSecondaryColor
            Layout.alignment: Qt.AlignTop
            Accessible.ignored: true // the sentence says it
          }

          Label
          {
            id: contacts_only_note
            objectName: "contactsOnlyNote"
            textFormat: Text.PlainText
            Layout.fillWidth: true
            text: qsTr( "Only your contacts see this value." )
            wrapMode: Text.WordWrap
            font.pointSize: theme.fontSizeCaption
            color: theme.textSecondaryColor
          }
        }

        ActionButton
        {
          objectName: "profileRestoreButton"
          Layout.alignment: Qt.AlignHCenter
          //: The button that restores the default values.
          text: qsTr( "Restore" )
          onClicked: home_screen.loadFromController()
        }
      }
    }
  }
}
