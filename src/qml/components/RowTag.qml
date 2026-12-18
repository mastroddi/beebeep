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

// A small pill of a few words in a person's row: "Just found", "Contact to
// verify", "Blocked", "Admin". As wide as its words; given less width than
// that -- a narrow phone, a long language, the system's largest text -- the
// words wrap inside it, so that a tag is never cut and never runs over what
// stands beside it.
Rectangle
{
  id: row_tag

  property alias text: row_tag_label.text
  property alias textColor: row_tag_label.color
  property bool bold: false
  /** Its row says it in its own description: the words stay silent here. */
  property bool accessibleSilent: true
  /** The width of the line it may take: the flow's. */
  required property real availableWidth

  implicitWidth: Math.ceil( row_tag_label.contentWidth ) + 12
  implicitHeight: row_tag_label.implicitHeight + 2
  // Half of one line's height, on two lines too: a pill whose ends do not eat the words.
  radius: ( row_tag_metrics.height + 2 ) / 2
  color: theme.backgroundColor
  border.width: 1
  border.color: theme.dividerColor

  FontMetrics
  {
    id: row_tag_metrics
    font: row_tag_label.font
  }

  PlainLabel
  {
    id: row_tag_label
    anchors.centerIn: parent
    width: Math.min( Math.ceil( implicitWidth ), row_tag.availableWidth - 12 )
    horizontalAlignment: Text.AlignHCenter
    wrapMode: Text.Wrap
    font.pointSize: theme.fontSizeCaption
    font.weight: row_tag.bold ? Font.DemiBold : Font.Normal
    color: theme.textSecondaryColor
    Accessible.ignored: row_tag.accessibleSilent
  }
}
