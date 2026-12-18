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

// What "Bluetooth always on" switched off means for being found: shown only
// while it is off, by the choice of who can recognise this device and by the
// search's Bluetooth switch, with the same words in both places. With it off
// this device is on the air only during a search of its own, so whoever the
// choice names finds it only by searching at that moment.
//
// **Deliberately plain secondary text**, never a warning: off is a computer's
// default and a fair choice, and nothing is wrong.
Label
{
  objectName: "bluetoothFoundNote"

  // Whole paragraphs, not a first sentence with a second one joined: some languages put no space between the two.
  readonly property string words:
  {
    switch( appController.bluetoothRecognisedBy )
    {
    case "Everyone":
      //: "Bluetooth always on", "Settings" and "Network" as they are written on screen.
      return qsTr( "Others find you only if you search at the same time. To be found also when you are not searching, turn on “Bluetooth always on” in Settings > Network." )
    case "Contacts":
      //: "Bluetooth always on", "Settings" and "Network" as they are written on screen.
      return qsTr( "Others find you only if you search at the same time. To let your contacts find you also when you are not searching, turn on “Bluetooth always on” in Settings > Network." )
    case "ContactsAndGroupMembers":
      //: "Bluetooth always on", "Settings" and "Network" as they are written on screen.
      return qsTr( "Others find you only if you search at the same time. To let your contacts and the members of your groups find you also when you are not searching, turn on “Bluetooth always on” in Settings > Network." )
    default: // Nobody: the switch would change nothing for them
      return qsTr( "Others find you only if you search at the same time." )
    }
  }

  visible: !appController.bluetoothAlwaysOn
  textFormat: Text.PlainText
  wrapMode: Text.WordWrap
  color: theme.textSecondaryColor
  text: words
}
