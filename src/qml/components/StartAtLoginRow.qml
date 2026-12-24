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

// "Start BeeBEEP when you log in": the one row of the first-run screen and of
// Settings > Window. The owner decides what the switch holds and what a move
// of it does. windowHider exists on a desktop only, where this row is shown.
SettingsRow
{
  id: start_at_login_row

  property bool switchOn: false
  property bool switchEnabled: true
  /** Set by a test only: a Mac's own words. */
  property bool onMac: Qt.platform.os === "osx" || Qt.platform.os === "macos"
  signal switched( bool on )

  iconName: "monitor"
  title: qsTr( "Start BeeBEEP when you log in" )
  subtitle: start_at_login_row.onMac ? qsTr( "BeeBEEP stays in the Dock and receives your messages." )
            : typeof windowHider !== "undefined" && windowHider.isTrayAvailable()
            ? qsTr( "It stays in the system tray and receives your messages." )
            : qsTr( "It starts minimized and receives your messages." )
  trailing: ToggleSwitch
  {
    objectName: "startAtLoginSwitch"
    Accessible.name: start_at_login_row.title // the row's title: the switch has no text of its own
    enabled: start_at_login_row.switchEnabled
    checked: start_at_login_row.switchOn
    onToggled:
    {
      start_at_login_row.switched( checked )
      checked = Qt.binding( function() { return start_at_login_row.switchOn } )
    }
  }
}
