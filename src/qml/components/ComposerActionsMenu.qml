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

// **Deliberately no QtQuick.Controls import**: its own ContextMenu, an
// attached type, would shadow ContextMenu.qml below (ChatRowMenu.qml's way).

// The composer's "+": one button in the paperclip's old slot, opening the
// things the composer can add besides text -- "Photos and videos" (the
// system's gallery, where BeeBEEP has it), "Send a file", "Poll", "Preset
// messages" and whatever it gains later. A menu at the button on a
// larger screen, a sheet from the bottom with large entries on a phone
// (ContextMenu.qml, the same component as every list row's menu).
//
// **One entry more, never one button more**: the
// composer's row keeps its width on a phone. **Each entry carries its own
// condition** (`available`), so an entry added later is one line here; the
// caller states the facts (canSendFile, ...) and acts on triggered().
Item
{
  id: composer_actions

  /** A file can be offered here: every chat but BEEP, the room of whoever is online now. */
  property bool canSendFile: true
  /** The system's gallery can be opened here: where BeeBEEP has its picker (iOS today), a chat that takes a file, no pick already open. */
  property bool canPickMedia: false
  /** A poll can be sent here: a group or a private chat, never BEEP -- a vote there would reach a different set of people every minute. */
  property bool canSendPoll: true
  /** Code can be sent here: a desktop (pasting source from a phone is rare), a group or a private chat, never BEEP -- the room is one short line. */
  property bool canSendCode: false
  /** A picture of the screen can be taken now: a desktop, a chat that takes a file, no picture being taken. */
  property bool canTakeScreenshot: false
  /** Why Screenshot is turned off by the administrator ("Blocked by the administrator"); empty otherwise. The entry then stays, muted, its note the reason. */
  property string screenshotNote: ""
  /** The Mini Apps that make something for a chat (pluginController.chatMenuApps), a row each after everything else; empty in BEEP. */
  property var miniApps: []
  /** The menu is open: the button shows it in the accent colour. */
  readonly property bool opened: actions_menu.opened

  /** Every entry, available or not, in the order shown. */
  readonly property var allEntries: [
    { action: "pickMedia", text: qsTr( "Photos and videos" ), icon: "image", available: composer_actions.canPickMedia },
    { action: "sendFile", text: qsTr( "Send a file" ), icon: "file", available: composer_actions.canSendFile },
    { action: "poll", text: qsTr( "Poll" ), icon: "poll", available: composer_actions.canSendPoll },
    { action: "sendCode", text: qsTr( "Send code" ), icon: "code", available: composer_actions.canSendCode },
    { action: "screenshot", text: qsTr( "Screenshot" ), icon: "camera", available: composer_actions.canTakeScreenshot || composer_actions.screenshotNote.length > 0,
      note: composer_actions.screenshotNote },
    { action: "presetMessages", text: qsTr( "Preset messages" ), icon: "preset-message", available: true }
  ].concat( composer_actions.miniApps.map( ( app, index ) => ( { action: "miniApp/" + app.id, text: app.name, icon: app.icon, iconUrl: app.iconUrl,
                                                                available: true, startsGroup: index === 0 } ) ) )
  /** What the menu offers now. */
  readonly property var entries: allEntries.filter( entry => entry.available )

  /** A Mini App's row says "miniApp/<id>". */
  signal triggered( string action )

  function open()
  {
    actions_menu.popupAbove( plus_button )
  }

  function close()
  {
    actions_menu.close()
  }
  /** Says something at the button, as a refused entry's outcome: "The screen could not be captured." */
  function notify( message )
  {
    plus_button.confirm( message )
  }

  implicitWidth: plus_button.implicitWidth
  implicitHeight: plus_button.implicitHeight

  IconButton
  {
    id: plus_button
    objectName: "composerPlusButton"
    anchors.fill: parent
    name: "plus"
    color: composer_actions.opened ? theme.accentColor : theme.textSecondaryColor
    //: A button: the verb.
    text: qsTr( "Add" )
    hoverWordShown: !composer_actions.opened // "Add" would sit over the menu's last entry
    Accessible.role: Accessible.ButtonMenu
    onClicked: composer_actions.opened ? composer_actions.close() : composer_actions.open()
  }

  ContextMenu
  {
    id: actions_menu
    objectName: "composerActionsMenu"
    entries: composer_actions.entries
    // A muted entry says why at the button, the menu gone: nothing else happens.
    onTriggered: ( action ) =>
    {
      const entry = composer_actions.allEntries.find( candidate => candidate.action === action )
      if( entry && entry.note && entry.note.length > 0 )
        composer_actions.notify( entry.note )
      else
        composer_actions.triggered( action )
    }
  }
}
