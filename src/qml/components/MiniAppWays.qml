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

// How a Mini App is used, before its Start: one person (alone), a group
// (with others), or both. **Information, never buttons**: the secondary
// text's colour, no frame, nothing to press. One name for a screen reader
// says both.
Item
{
  id: mini_app_ways

  /** A plugin map of pluginController.plugins: its soloModes and groupModes. */
  property var plugin: ( {} )
  /** Each icon keeps its own place, empty when it does not apply: in a list, the icons and what follows them stand one under the other. */
  property bool inColumns: false
  readonly property bool alone: ( mini_app_ways.plugin.soloModes || [] ).length > 0
  readonly property bool withOthers: ( mini_app_ways.plugin.groupModes || [] ).length > 0

  implicitWidth: ways_row.implicitWidth
  implicitHeight: ways_row.implicitHeight

  Accessible.role: Accessible.StaticText
  Accessible.name: mini_app_ways.alone && mini_app_ways.withOthers
    //: Beside a Mini App's Start button, for a screen reader: how it can be used.
    ? qsTr( "Alone or with others" )
    //: Beside a Mini App's Start button, for a screen reader: how it can be used.
    : mini_app_ways.alone ? qsTr( "Alone" )
    //: Beside a Mini App's Start button, for a screen reader: how it can be used.
    : qsTr( "With others" )

  Row
  {
    id: ways_row
    anchors.verticalCenter: parent.verticalCenter
    spacing: 6

    Icon
    {
      objectName: "miniAppWaysAlone"
      visible: mini_app_ways.alone || mini_app_ways.inColumns
      opacity: mini_app_ways.alone ? 1 : 0
      name: "user"
      size: 20
      color: theme.textSecondaryColor
      Accessible.ignored: true
    }

    Icon
    {
      objectName: "miniAppWaysWithOthers"
      visible: mini_app_ways.withOthers || mini_app_ways.inColumns
      opacity: mini_app_ways.withOthers ? 1 : 0
      name: "users"
      size: 20
      color: theme.textSecondaryColor
      Accessible.ignored: true
    }
  }
}
