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

// The copy icon after a value shown on the same line (an address, a
// folder, a password, the version): a press puts `value` on the
// clipboard, "Copied" shows on the icon for a moment and a screen reader
// says it -- nothing is added to the page, nothing moves.
//
// **One component for every copied value**: the clipboard, the words and
// the confirmation live here once, translated once. A label that copies
// at a tap (About's version) calls copy() from its own TapHandler: the
// icon stays the one control a keyboard and a screen reader reach.
//
// **Deliberately not for a command that copies** (the connection test's
// "Copy results", a message's menu, the code viewer's toolbar): their
// own word or place says what they copy, and they keep their own look.
IconButton
{
  id: copy_button

  /** What a press puts on the clipboard: the value as a person pastes it, which may differ from what is shown. */
  property string value
  /** Which value, said after "Copy" by a screen reader: a page may hold more than one ("Address", the folder itself). */
  property string valueName

  /**
   * @brief Puts value on the clipboard and confirms it on the icon: "Copied", shown for a moment and said to a screen reader.
   */
  function copy()
  {
    clipboardController.setText( value ) // copies: the one copy of a value shown on a line
    //: Shown for a moment on a copy icon, once its value is on the clipboard.
    confirm( qsTr( "Copied" ) )
  }

  subtle: true
  name: "copy"
  //: A button: copies the value beside it. Its tooltip and accessible name.
  text: qsTr( "Copy" )
  Accessible.description: valueName
  onClicked: copy()
}
