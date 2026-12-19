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
import "PresenceText.js" as PresenceText

// Our own status, a card with one row: Available, Busy for a few hours, or
// In a call (BeeBEEP's, while a call is on). A tap offers Busy for each
// length, and Available while Busy; Busy always ends by itself.
//
// **On the You tab's first page, whatever the device, and only there**: a
// phone's is YouScreen.qml, a computer's or a tablet's the profile itself
// (MyProfileScreen.qml). The profile opened as a page over another, as a
// phone's You opens it, leaves the card out on every device: the page it
// came from has it.
SettingsSection
{
  id: own_status_section

  SettingsRow
  {
    id: status_row
    objectName: "youStatusRow"
    iconName: PresenceText.markIcon( appController.ownPresence )
    title: qsTr( "My status" )
    value: PresenceText.ownLine( appController.ownPresence, appController.ownBusyEndsAt )
    valueColor: PresenceText.wordColor( appController.ownPresence, theme )
    navigates: true
    showsChevron: false
    onClicked: status_menu.popupAt( status_row, 0, status_row.height )

    // Inside the row, not the card: the card lays out what it holds as rows.
    ContextMenu
    {
      id: status_menu
      objectName: "youStatusMenu"
      entries:
      {
        const list = []
        if( appController.ownPresence === "busy" )
          list.push( { action: "available", text: PresenceText.ownLine( "", null ), icon: "check" } )
        const hours = appController.busyHoursChoices
        for( let i = 0; i < hours.length; ++i )
          list.push( { action: "busy:" + hours[ i ], text: PresenceText.busyForHours( hours[ i ] ), icon: "clock" } )
        return list
      }
      onTriggered: function( action )
      {
        if( action === "available" )
          appController.setAvailable()
        else if( action.startsWith( "busy:" ) )
          appController.setBusyForHours( parseInt( action.substring( 5 ) ) )
      }
    }
  }
}
