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

// "Remove %1 from list" asks first: the person leaves the lists, the
// conversation stays under Archive, and they come back by themselves if
// they connect again. A ConfirmDialog: Remove in the danger colour, Cancel
// with the focus, so Enter never removes. The caller sets name, centers it
// and handles removeConfirmed().
ConfirmDialog
{
  id: remove_from_list_dialog

  /** The person's name, as the caller shows it. */
  property string name

  signal removeConfirmed()

  // The name first, as every title that names a person; the body says what follows.
  //: A dialog's title: a person's name - what is about to be done ("Alessandra - Remove from list").
  heading: qsTr( "%1 - Remove from list" ).arg( remove_from_list_dialog.name )
  actions: ConfirmAction
  {
    text: qsTr( "Remove" )
    accessibleName: qsTr( "Remove %1 from list" ).arg( remove_from_list_dialog.name )
    destructive: true
    onTriggered: remove_from_list_dialog.removeConfirmed()
  }

  Label
  {
    textFormat: Text.PlainText
    width: remove_from_list_dialog.availableWidth
    wrapMode: Text.WordWrap
    text: qsTr( "%1 leaves your list. Your conversation stays under Archive. If %1 connects again, they come back by themselves, not as a contact." ).arg( remove_from_list_dialog.name )
  }
}
