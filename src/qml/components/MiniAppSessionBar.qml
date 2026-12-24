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

// The bar on top of every screen of a phone while a live mini-app session
// runs here and no mini app is in front (Shell.qml, in the top column with
// the call's bar): the mini app's name and "session in progress" -- no word
// that says someone is playing, an office's screen shows it too; a tap
// shows it again, as it was -- its page never stopped (MiniAppViewHost).
// While a participant that left is offered to continue, whom the session
// waits for instead. One line, the whole bar the button: a full touch
// target, a visible focus, announced politely as it appears.
AbstractButton
{
  id: mini_app_session_bar

  /** The game's name ("Card games"); empty hides nothing, the caller decides `visible`. */
  property string gameName: ""
  /** The Mini App's own icon (image://miniapp); empty: the "play" glyph. */
  property string iconSource: ""
  /** Whom the session waits for (the guests offered to continue it); empty: it is simply in progress. */
  property var waitingFor: []

  readonly property real safeTop: SafeArea.margins.top
  readonly property string sentence: mini_app_session_bar.waitingFor.length > 0
    //: The bar that brings a running mini app back on a phone, while a participant that left is offered to continue: %1 is who.
    ? qsTr( "Waiting for %1" ).arg( mini_app_session_bar.waitingFor.join( ", " ) )
    //: The bar that brings a running mini app back on a phone: %1 is the mini app ("Card games").
    : qsTr( "%1: session in progress" ).arg( mini_app_session_bar.gameName )

  onVisibleChanged:
  {
    if( visible && gameName.length > 0 )
      mini_app_session_bar.Accessible.announce( mini_app_session_bar.sentence, Accessible.Polite )
  }
  // The wait begins or ends while the bar shows: said once, as at its appearing.
  onWaitingForChanged:
  {
    if( visible && gameName.length > 0 )
      mini_app_session_bar.Accessible.announce( mini_app_session_bar.sentence, Accessible.Polite )
  }

  Layout.fillWidth: true
  Layout.preferredHeight: Math.max( 48, bar_row.implicitHeight + 16 ) + safeTop
  focusPolicy: Qt.StrongFocus
  Accessible.role: Accessible.Button
  Accessible.name: mini_app_session_bar.sentence

  background: Rectangle
  {
    color: mini_app_session_bar.down ? Qt.alpha( theme.accentColor, 0.2 ) : Qt.alpha( theme.accentColor, 0.12 )
    border.width: mini_app_session_bar.visualFocus ? 2 : 0
    border.color: theme.accentColor

    Rectangle
    {
      anchors.bottom: parent.bottom
      width: parent.width
      height: 1
      color: theme.infoBannerBorderColor
    }
  }

  contentItem: Item
  {
    RowLayout
    {
      id: bar_row
      anchors.left: parent.left
      anchors.right: parent.right
      anchors.verticalCenter: parent.verticalCenter
      anchors.verticalCenterOffset: mini_app_session_bar.safeTop / 2
      anchors.leftMargin: theme.pageMargin
      anchors.rightMargin: theme.pageMargin
      spacing: 10

      Icon
      {
        objectName: "miniAppSessionBarPlay"
        visible: mini_app_session_bar.iconSource.length === 0
        name: "play"
        size: 18
        color: theme.accentColor
        Accessible.ignored: true
      }

      Image
      {
        objectName: "miniAppSessionBarIcon"
        Layout.preferredWidth: 24
        Layout.preferredHeight: 24
        visible: mini_app_session_bar.iconSource.length > 0
        source: mini_app_session_bar.iconSource
        fillMode: Image.PreserveAspectFit
        smooth: true
        sourceSize: Qt.size( 24 * Screen.devicePixelRatio, 24 * Screen.devicePixelRatio )
        Accessible.ignored: true
      }

      PlainLabel
      {
        Layout.fillWidth: true
        text: mini_app_session_bar.sentence
        elide: Text.ElideRight
        font.weight: Font.DemiBold
        color: theme.textPrimaryColor
        Accessible.ignored: true
      }
    }
  }
}
