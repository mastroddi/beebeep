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
import QtQuick.Controls.Material

// The card every dialog of BeeBEEP is drawn on, whatever the style: a
// surface with the card radius and a divider-coloured edge, BeeBEEP's own
// veil over the rest of the window, and the title strip in the card's
// colour. What a dialog says, its margins and its buttons stay its own.
//
// **Deliberately no insets**: a style may draw its dialog's background
// outside the dialog (FluentWinUI3 sets every inset to -32, room for its
// shadow), and with a background of ours in its place the card grew by
// that much on each side -- the words 48 px from its edge instead of 16.
// The card is the dialog's own rectangle, on every style.
//
// **The title is heading, never title**: the style's title strip is a Label
// in AutoText, which renders markup and fetches an <img> a name may carry
// (see PlainLabel.qml), and one created with its words lays them out before
// any later textFormat could help. So the strip is made plain first and the
// title follows heading only from then on. The QML conventions test refuses
// a title set on a dialog.
//
// **The title wraps, never elides**: every style's strip elides on one
// line, which cut a long title on a phone ("Use a separate ident..."); the
// strip is the dialog's width, so its words wrap onto as many lines as they
// need (WhatsApp wraps a dialog's title too).
Dialog
{
  id: card_dialog

  /** The dialog's title, shown as written. */
  property string heading

  Component.onCompleted:
  {
    if( header && header.textFormat !== undefined )
    {
      header.textFormat = Text.PlainText
      header.wrapMode = Text.Wrap
      header.elide = Text.ElideNone
    }
    title = Qt.binding( () => card_dialog.heading )
  }

  modal: true
  // **Deliberately no exit transition, on every style**: a modal dialog's veil takes every tap until its close has
  // run, so with the style's fade and shrink (220 ms) a tap the moment after a verb -- on the screen behind, or a
  // second tap of a quick hand -- was swallowed and nothing happened. The card goes at once; the opening keeps the
  // style's.
  exit: null

  leftInset: 0
  topInset: 0
  rightInset: 0
  bottomInset: 0

  // The title header stays the platform style's own -- a custom header
  // Label made Fusion's Dialog report an implicitHeight binding loop (its
  // implicit size feeds the width the header wraps to).
  background: Rectangle
  {
    color: theme.dialogColor
    radius: theme.cardRadius
    border.width: 1
    border.color: theme.dialogBorderColor
  }

  // The veil over the rest of the window: the platform style's is too faint on a dark ground.
  Overlay.modal: Rectangle { color: theme.modalDimColor }

  // The platform style paints its title strip with the window color: the dialog's own, so the strip is not a band of another tone.
  palette.window: theme.dialogColor
  // Material paints it with Material.dialogColor instead, which follows a Material.background set on the dialog itself and nothing
  // else (the window's does not reach a popup): the card's colour here too, or a grey band on a white card on Android. Inert under any
  // other style.
  Material.background: theme.dialogColor
  // **Deliberately set again at every opening**: closed, a popup that sets a palette role of its own misses the
  // window's palette changes, and opened after a switch from dark to light it drew the dark theme's light text on
  // white. Setting one of its own roles makes Qt read the window's palette again, all of it.
  onAboutToShow: palette.window = Qt.binding( () => theme.dialogColor )
}
