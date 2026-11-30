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

// A small tag beside a sender's name in a bubble: "Business" for a venue over
// Bluetooth, in honey; the short fingerprint of a key whose name alone could
// mislead, neutral (outlined in the bubble's secondary colour): honey is for
// a business alone. The words are the mark, never the colour alone, and a
// screen reader hears them as written.
Rectangle
{
  id: sender_tag

  /** What the tag says. */
  required property string text
  /** A monospaced text, for a fingerprint. */
  property bool isCode: false
  /** Outlined, with no fill: a tag that must not read as a business's. */
  property bool isNeutral: false
  /** The outline and the words of a neutral tag: the bubble's secondary colour, already checked for contrast on it. */
  property color neutralColor: theme.textSecondaryColor

  implicitWidth: sender_tag_label.implicitWidth + 12
  implicitHeight: sender_tag_label.implicitHeight + 2
  radius: height / 2
  color: sender_tag.isNeutral ? "transparent" : theme.honeySoftColor
  border.width: sender_tag.isNeutral ? 1 : 0
  border.color: sender_tag.neutralColor

  Accessible.role: Accessible.StaticText
  Accessible.name: sender_tag.text

  Label
  {
    id: sender_tag_label
    textFormat: Text.PlainText
    anchors.centerIn: parent
    text: sender_tag.text
    font.pointSize: theme.fontSizeCaption
    font.weight: Font.DemiBold
    font.family: sender_tag.isCode ? themeController.fixedFontFamily : font.family
    color: sender_tag.isNeutral ? sender_tag.neutralColor : theme.textOnHoneyColor
    Accessible.ignored: true
  }
}
