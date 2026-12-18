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
import QtQuick.Layouts

// A line of text that may say something went well: a check in the accent
// colour before its first line, at the text's own size.
//
// **The check decorates**: the words say it all, so a screen reader hears
// only them, and colour alone never carries the news.
RowLayout
{
  id: checked_line

  property string text
  /** True: the check before the words. False: the words alone, where they would be without it. */
  property bool checked: false
  property alias color: line_label.color
  property alias font: line_label.font

  spacing: 4

  FontMetrics
  {
    id: line_metrics
    font: line_label.font
  }

  Icon
  {
    objectName: "checkedLineIcon"
    visible: checked_line.checked
    name: "check"
    size: Math.round( line_metrics.height ) // the drawing fills about two thirds of it: as tall as the letters
    color: theme.accentColor
    Layout.alignment: Qt.AlignTop
    Accessible.ignored: true
  }

  PlainLabel
  {
    id: line_label
    objectName: "checkedLineText"
    Layout.fillWidth: true
    text: checked_line.text
    color: theme.textPrimaryColor
    horizontalAlignment: Text.AlignLeft
    wrapMode: Text.WordWrap
  }
}
