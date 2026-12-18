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

// The honey "5.x" tag of a peer reached through the BeeBEEP 5.x bridge:
// one component for the chat list's row, the Users list's row and the
// chat's header. With the pointer over it a tooltip says what it means:
// LegacyPeerNote's sentence, naming the version the peer announced on its
// current connection when there is one and "5.x" otherwise.
//
// **Never only in the tooltip**: there is no hover by touch, so the note at
// the top of the chat and the notice on the contact's detail say the same,
// and a screen reader hears the tag in full -- "BeeBEEP 5.x", the sentence
// as its description. The version is a name, not a phrase, so the badge is
// not translated.
Rectangle
{
  id: legacy_tag

  /** The person the tag belongs to, named in the tooltip. */
  required property string personName
  /** The version the peer announced on its current connection, or empty when none is known now. */
  property string version
  /** Whether the peer is a pre-native BeeBEEP 6 met as a 5.x: LegacyPeerNote's preNative. */
  property bool preNative: false
  /** Whether the peer runs a 5.x before 5.8.6: LegacyPeerNote's tooOld. */
  property bool tooOld: false

  /** A tap or a long press on it is tapped() or longPressed(), not the row's: for a row whose own tap does something else. */
  property bool takesTaps: false

  signal tapped()
  signal longPressed()

  readonly property string explanation: legacy_tag_note.text

  LegacyPeerNote
  {
    id: legacy_tag_note
    personName: legacy_tag.personName
    version: legacy_tag.version
    preNative: legacy_tag.preNative
    tooOld: legacy_tag.tooOld
  }

  implicitWidth: legacy_tag_label.implicitWidth + 12
  implicitHeight: legacy_tag_label.implicitHeight + 2
  radius: height / 2
  color: theme.honeySoftColor

  Accessible.role: Accessible.StaticText
  Accessible.name: "BeeBEEP 5.x"
  Accessible.description: explanation

  Label
  {
    id: legacy_tag_label
    textFormat: Text.PlainText
    anchors.centerIn: parent
    text: "5.x"
    font.pointSize: theme.fontSizeCaption
    font.weight: Font.DemiBold
    color: theme.textOnHoneyColor
    Accessible.ignored: true
  }

  HoverHandler { id: legacy_tag_hover }

  TapHandler
  {
    enabled: legacy_tag.takesTaps
    margin: 6
    gesturePolicy: TapHandler.ReleaseWithinBounds // an exclusive grab: the row under it does not see the press
    onTapped: legacy_tag.tapped()
    onLongPressed: legacy_tag.longPressed()
  }

  PlainToolTip
  {
    visible: legacy_tag_hover.hovered
    delay: 600
    plainText: parent.explanation
  }
}
