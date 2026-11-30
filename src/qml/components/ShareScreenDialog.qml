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

// BeeBEEP's own confirmation before a mode that captures the screen is
// offered (PluginMode::capturesScreen): asked every time, by BeeBEEP and
// never by the plugin, so every honest plugin asks the same. It names who
// will see the screen and says what they will see -- every window and every
// notification -- before anything leaves. A ConfirmDialog: Share is its
// filled verb, Cancel the reject; nothing is sent until Share
// (onShareConfirmed).
ConfirmDialog
{
  id: share_screen_dialog

  /** Who will see the screen, by name. */
  property string viewerName: ""

  /** Share was chosen: the dialog has closed. */
  signal shareConfirmed()

  actions: ConfirmAction
  {
    icon.name: "monitor"
    text: qsTr( "Share" )
    accessibleName: qsTr( "Share your screen with %1" ).arg( share_screen_dialog.viewerName )
    onTriggered: share_screen_dialog.shareConfirmed()
  }

  // The name first, as every title that names a person; the question opens the body, where a long name wraps.
  //: A dialog's title: a person's name - the service ("Alessandra - Screen sharing").
  heading: qsTr( "%1 - %2" ).arg( share_screen_dialog.viewerName ).arg( qsTr( "Screen sharing" ) )

  Column
  {
    width: share_screen_dialog.availableWidth
    spacing: 8

    PlainLabel
    {
      objectName: "shareScreenDialogQuestion"
      width: parent.width
      wrapMode: Text.WordWrap
      font.bold: true
      text: qsTr( "Share your screen with %1?" ).arg( share_screen_dialog.viewerName )
    }

    PlainLabel
    {
      objectName: "shareScreenDialogText"
      width: parent.width
      wrapMode: Text.WordWrap
      text: qsTr( "%1 will see everything on your screen while you share it, notifications too. You can stop at any time." ).arg( share_screen_dialog.viewerName )
    }
  }
}
