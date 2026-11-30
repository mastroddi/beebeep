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

// The strip of a mode that rings, on top of every screen while it lasts
// (Shell.qml, above the TopBanners: nothing is more urgent): someone rings
// here -- Answer and Decline --, or this side rings someone -- Cancel, then
// what became of it. RingController decides every state and word; this
// only draws them. **One strip for both**: who (the avatar and the line),
// then the buttons -- beside the line on a computer, under it on a phone,
// each a full touch target. The way out of a ring (Decline, Cancel) is
// outlined in dangerColor, never a filled red block; the way in (Answer)
// is the filled one. Said to a screen reader as it appears, assertively
// for a ring (someone waits), politely for the caller's own; Tab goes
// Decline then Answer, the visual order.
Rectangle
{
  id: ring_strip

  /** Who: {userId, displayName, colorHex, avatarVersion}. */
  property int userId: 0
  property string displayName
  property string colorHex
  property var avatarVersion: 0
  /** The line ("Laura is calling: Voice call", "Calling Laura..."). */
  property string text
  /** The mode's icon on Answer ("phone"); the generic plugin glyph ("ball", as the header's) when the mode names none. */
  property string iconName
  /** Someone rings here: Answer is offered and the strip is announced assertively. */
  property bool incoming: false
  /** Said to a screen reader as it appears; false while the ring window says it instead. */
  property bool announced: true
  /** The way out is offered: Decline (incoming) or Cancel. */
  property bool cancellable: true
  property string cancelText: incoming ? qsTr( "Decline" ) : qsTr( "Cancel" )

  signal answered()
  signal cancelled()

  readonly property real topInset: SafeArea.margins.top
  /** A phone's width: the buttons go under the line. */
  readonly property bool narrow: width < 520

  Layout.fillWidth: true
  Layout.preferredHeight: strip_layout.implicitHeight + 16 + topInset
  color: theme.infoBannerColor
  Accessible.role: Accessible.AlertMessage
  Accessible.name: text

  function announceIfShown()
  {
    if( ring_strip.announced && ring_strip.visible && ring_strip.text.length > 0 )
      ring_strip.Accessible.announce( ring_strip.text, ring_strip.incoming ? Accessible.Assertive : Accessible.Polite )
  }
  onVisibleChanged: announceIfShown()
  onTextChanged: announceIfShown()

  Rectangle
  {
    anchors.bottom: parent.bottom
    width: parent.width
    height: 1
    color: theme.infoBannerBorderColor
  }

  GridLayout
  {
    id: strip_layout
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.top: parent.top
    anchors.topMargin: 8 + ring_strip.topInset
    anchors.leftMargin: 12
    anchors.rightMargin: 12
    columns: ring_strip.narrow ? 1 : 2
    rowSpacing: 8
    columnSpacing: 12

    RowLayout
    {
      Layout.fillWidth: true
      spacing: 12

      AvatarImage
      {
        Layout.preferredWidth: theme.avatarHeaderSize
        Layout.preferredHeight: theme.avatarHeaderSize
        userId: ring_strip.userId
        displayName: ring_strip.displayName
        colorHex: ring_strip.colorHex
        avatarVersion: ring_strip.avatarVersion
      }

      PlainLabel
      {
        Layout.fillWidth: true
        text: ring_strip.text
        wrapMode: Text.Wrap
        font.weight: ring_strip.incoming ? Font.DemiBold : Font.Normal
        color: theme.textPrimaryColor
      }
    }

    RowLayout
    {
      Layout.fillWidth: ring_strip.narrow
      spacing: 8

      ActionButton
      {
        id: cancel_button
        objectName: "ringCancelButton"
        wide: true
        kind: "danger"
        visible: ring_strip.cancellable
        Layout.fillWidth: ring_strip.narrow
        text: ring_strip.cancelText
        iconName: "phone-off"
        onClicked: ring_strip.cancelled()
      }

      ActionButton
      {
        id: answer_button
        objectName: "ringAnswerButton"
        wide: true
        kind: "filled"
        visible: ring_strip.incoming
        Layout.fillWidth: ring_strip.narrow
        text: qsTr( "Answer" )
        iconName: ring_strip.iconName.length > 0 ? ring_strip.iconName : "ball"
        onClicked: ring_strip.answered()
      }
    }
  }
}
