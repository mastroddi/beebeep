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

// The confirmation of an action on several people: whom it is done for,
// their names cut short ("Luca, Laura and 4 others", UserSelection's
// shortNames()), what it changes when that is worth saying, then one line
// per reason someone is skipped, naming them. The Users list's selection
// and Settings > Office's "Add everyone connected" ask with it alike.
ConfirmDialog
{
  id: people_dialog

  /** Whom the action is done for, cut short. */
  property string names
  /** What the action changes for them, when worth saying; empty for nothing. */
  property string consequence
  /** One sentence per reason someone is skipped, naming them. */
  property var skipped: []
  /** The button's verb. */
  property string verb
  /** The verb loses people (Remove): outlined in the danger colour, Cancel in focus. */
  property bool destructiveVerb: false

  /** The verb pressed, once the dialog has closed. */
  signal confirmed()

  actions: ConfirmAction
  {
    text: people_dialog.verb
    destructive: people_dialog.destructiveVerb
    onTriggered: people_dialog.confirmed()
  }

  PlainLabel
  {
    objectName: "peopleConfirmNames"
    width: people_dialog.availableWidth
    wrapMode: Text.WordWrap
    text: people_dialog.names
  }

  PlainLabel
  {
    objectName: "peopleConfirmConsequence"
    visible: people_dialog.consequence.length > 0
    width: people_dialog.availableWidth
    topPadding: 8
    wrapMode: Text.WordWrap
    text: people_dialog.consequence
  }

  Repeater
  {
    model: people_dialog.skipped

    PlainLabel
    {
      required property string modelData

      objectName: "peopleConfirmSkipped"
      width: people_dialog.availableWidth
      topPadding: 8
      wrapMode: Text.WordWrap
      color: theme.textSecondaryColor
      text: modelData
    }
  }
}
