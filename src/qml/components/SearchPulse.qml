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

// BeeBEEP's logo while it looks for other users: rings grow out of it and
// fade, one after the other, like a sonar -- so "still looking" reads at a
// glance, apart from "has not found anyone", where everything stands still.
// **Deliberately render-thread animators only** (scale, opacity): nothing is
// bound per frame, and the GUI thread pays nothing while they run. They run
// only while looking AND in sight AND BeeBEEP in front AND the system asks
// for no reduced motion; otherwise the logo stands alone, as before, and the
// title says what the motion would. The rings are never read by a screen
// reader: the title is.
Item
{
  id: search_pulse

  /** Whether BeeBEEP is looking now. */
  property bool looking: false
  /** The logo's side. */
  property real logoSize: 72
  /** How far a ring grows, in logo sides: the item is that wide, so a ring never runs over the text around it. */
  readonly property real c_ringReach: 1.7
  /** The rings move: looking, in sight, the application in front, no reduced motion asked. */
  readonly property bool moving: looking && visible && Qt.application.state === Qt.ApplicationActive && !theme.reducedMotion

  readonly property int c_ringCount: 2
  readonly property int c_ringMsecs: 2400

  implicitWidth: logoSize * c_ringReach
  implicitHeight: logoSize * c_ringReach

  Repeater
  {
    model: search_pulse.c_ringCount

    Rectangle
    {
      id: ring

      required property int index

      objectName: "searchPulseRing"
      anchors.centerIn: parent
      width: search_pulse.logoSize
      height: width
      radius: width / 2
      color: "transparent"
      border.color: theme.accentColor
      border.width: 2
      opacity: 0
      Accessible.ignored: true

      // Stopped: back to nothing, the logo alone.
      Connections
      {
        target: search_pulse
        function onMovingChanged()
        {
          if( !search_pulse.moving )
          {
            ring.opacity = 0
            ring.scale = 1
          }
        }
      }

      SequentialAnimation
      {
        id: ring_animation
        running: search_pulse.moving

        // Each ring a share of the period later: evenly apart.
        PauseAnimation { duration: ring.index * search_pulse.c_ringMsecs / search_pulse.c_ringCount }

        SequentialAnimation
        {
          loops: Animation.Infinite

          ParallelAnimation
          {
            ScaleAnimator { target: ring; from: 1; to: search_pulse.c_ringReach; duration: search_pulse.c_ringMsecs; easing.type: Easing.OutCubic }
            OpacityAnimator { target: ring; from: 0.55; to: 0; duration: search_pulse.c_ringMsecs; easing.type: Easing.OutCubic }
          }
        }
      }
    }
  }

  Image
  {
    anchors.centerIn: parent
    width: search_pulse.logoSize
    height: search_pulse.logoSize
    source: theme.dark ? "qrc:/icons/beebeep-dark.svg" : "qrc:/icons/beebeep.svg"
    sourceSize: Qt.size( search_pulse.logoSize * Screen.devicePixelRatio, search_pulse.logoSize * Screen.devicePixelRatio )
    fillMode: Image.PreserveAspectFit
    opacity: 0.85
    Accessible.ignored: true
  }
}
