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

// Settings > Security: the automatic acceptance of a contact's new
// security key, deleting securely, and -- on a computer with no keyring --
// where the key to the data is kept.
SettingsPage
{
  id: security_page
  objectName: "settingsSecurity"
  title: qsTr( "Security" )

  SettingsSection
  {
    Layout.fillWidth: true

    // On by default, so a contact who starts again from scratch never frightens
    // anyone -- a neutral note in that chat is all that shows. Turning
    // it off is for users who want to confirm every new key themselves
    // (ConversationScreen.qml's warning bar). Contacts verified in
    // person are protected either way. An administrator's rc may turn it
    // off for everyone, never on: the row then shows off, with the mark.
    SettingsRow
    {
      id: auto_accept_keys_row
      objectName: "autoAcceptKeysRow"
      iconName: "shield"
      lockedByAdministrator: appController.autoAcceptKeyChangesLocked
      title: qsTr( "Accept new security keys automatically" )
      subtitle: qsTr( "A contact's security key changes when they start again on a new device or lose their data. Turn this off to confirm each new key yourself: until you do, messages with that contact that pass through other users can't be delivered. Keys of contacts verified in person are never replaced automatically." )
      trailing: ToggleSwitch
      {
        objectName: "autoAcceptKeysSwitch"
        Accessible.name: auto_accept_keys_row.title // the row's title: the switch has no text of its own
        checked: appController.autoAcceptKeyChanges
        onToggled: appController.updateAutoAcceptKeyChanges( checked )
      }
    }

    // Off by default until it has been tried in the field. On, SQLite
    // overwrites what a delete frees and the WAL is emptied after it; an
    // administrator's rc may set it, and the row then shows the mark.
    SettingsRow
    {
      id: secure_delete_row
      objectName: "secureDeleteRow"
      iconName: "trash"
      lockedByAdministrator: appController.secureDeleteLocked
      title: qsTr( "Always delete data securely" )
      subtitle: qsTr( "Deleted messages and files are overwritten in BeeBEEP's databases, not only removed. It applies to what you delete from now on." )
      trailing: ToggleSwitch
      {
        objectName: "secureDeleteSwitch"
        Accessible.name: secure_delete_row.title // the row's title: the switch has no text of its own
        checked: appController.deletesSecurely
        onToggled: appController.updateDeletesSecurely( checked )
      }
    }

    // Only on a computer with no keyring: the notice's own words, always
    // here even once the notice is hidden, and the switch that brings it
    // back at a start.
    SettingsRow
    {
      id: keyring_absent_row
      objectName: "keyringAbsentRow"
      visible: typeof keyringAbsentNotice !== "undefined" && keyringAbsentNotice.withoutKeyring
      iconName: "lock"
      title: qsTr( "Show this notice at start" )
      subtitle: typeof keyringAbsentNotice !== "undefined" ? keyringAbsentNotice.text : ""
      trailing: ToggleSwitch
      {
        objectName: "keyringAbsentSwitch"
        Accessible.name: keyring_absent_row.title // the row's title: the switch has no text of its own
        checked: typeof keyringAbsentNotice !== "undefined" && keyringAbsentNotice.shownAtStart
        onToggled: keyringAbsentNotice.shownAtStart = checked
      }
    }
  }
}
