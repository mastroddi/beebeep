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

// Turns a triggered appActions command into a screen: AppActions only states
// the intent, the navigator -- Shell.qml -- knows how to get there. Quit and
// Show are not here: src/app/Main.cpp handles those, they are about the
// process and the window, not a screen. Its own component so a test can prove
// "triggered -> opens what it says" against a stand-in navigator.
Item
{
  id: router

  // Anything with showSettings()/showAbout()/showTipOfTheDay()/showLegacyImport()/showBackup()/showRestoreBackup()/showFileTransfers()/showSearch()/showPresetMessages()/showApp() -- Shell.qml.
  required property var navigator

  Connections
  {
    target: appActions.settings
    function onTriggered() { router.navigator.showSettings() }
  }

  Connections
  {
    target: appActions.about
    function onTriggered() { router.navigator.showAbout() }
  }

  Connections
  {
    target: appActions.tipOfTheDay
    function onTriggered() { router.navigator.showTipOfTheDay() }
  }

  Connections
  {
    target: appActions.importLegacy
    function onTriggered() { router.navigator.showLegacyImport() }
  }

  Connections
  {
    target: appActions.backUp
    function onTriggered() { router.navigator.showBackup() }
  }

  Connections
  {
    target: appActions.restoreBackup
    function onTriggered() { router.navigator.showRestoreBackup() }
  }

  Connections
  {
    target: appActions.fileTransfers
    function onTriggered() { router.navigator.showFileTransfers() }
  }

  Connections
  {
    target: appActions
    function onAppRequested( plugin_id, with_others ) { router.navigator.showApp( plugin_id, with_others ) }
  }

  Connections
  {
    target: appActions.find
    function onTriggered() { router.navigator.showSearch() }
  }

  Connections
  {
    target: appActions.presetMessages
    function onTriggered() { router.navigator.showPresetMessages() }
  }
}
