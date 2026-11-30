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

// The keys of appActions where no menu bar holds them: Windows and Linux,
// which have no in-window menu bar (as WhatsApp Desktop), and macOS with
// its bar hidden for screenshots. One Shortcut per action, bound to its
// key (the platform's standard one, or the person's own) and to its
// trigger(), on every screen -- first run and recovery included, so Quit
// always answers. **Never beside a menu bar**, whose items carry the same
// keys (macOS shows them in its menus), so a key never fires twice -- **but
// Hide**, which no menu holds (macOS's application menu has its own Hide):
// the person's own hide key answers beside the bar too. **Never on a phone
// or tablet**, where no app quits from a key.
Item
{
  id: app_shortcuts
  objectName: "appShortcuts"

  /** A phone or a tablet: no keys of ours. */
  required property bool isMobile
  /** A menu bar is shown, holding the keys itself. */
  required property bool menuBarShown
  /** Whether the keys answer: a computer with no menu bar. */
  readonly property bool active: !app_shortcuts.isMobile && !app_shortcuts.menuBarShown
  /** Whether Hide's key answers: any computer, its menu bar holding no Hide. */
  readonly property bool hideActive: !app_shortcuts.isMobile

  /** Every command a key may reach; one with no key stays inert. */
  readonly property var actions: [ appActions.settings, appActions.find, appActions.presetMessages, appActions.fileTransfers,
                                   appActions.importLegacy, appActions.openResourceFolder, appActions.openDataFolder,
                                   appActions.about, appActions.hide, appActions.quit ]

  // Each Shortcut inside an Item of its own: a Shortcut finds its window
  // through its parent items, which an Instantiator's objects do not have.
  Repeater
  {
    model: app_shortcuts.actions

    delegate: Item
    {
      id: action_keys
      required property var modelData

      Shortcut
      {
        // AppAction.shortcut: a standard key (an int, every key the
        // platform binds to it) or the person's own (its text); undefined for none.
        sequences: action_keys.modelData.shortcut !== undefined ? [ action_keys.modelData.shortcut ] : []
        enabled: ( action_keys.modelData === appActions.hide ? app_shortcuts.hideActive : app_shortcuts.active )
          && action_keys.modelData.shortcut !== undefined && action_keys.modelData.enabled
        onActivated: action_keys.modelData.trigger()
      }
    }
  }
}
