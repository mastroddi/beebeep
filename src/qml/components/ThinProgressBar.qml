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
import QtQuick.Templates as T

// A thin progress bar with round ends, the same on every platform: for a
// banner, where the style's own would weigh more than the words above it.
//
// **Deliberately the template of ProgressBar, not two rectangles**: its
// role, its value for a screen reader, its mirroring in a right-to-left
// language and its properties (from, to, value, indeterminate) are Qt's.
//
// Nothing measured yet (indeterminate): a piece runs along the track, on
// the render thread, only while in sight with BeeBEEP in front. With less
// motion asked of the system the track stays empty and still.
T.ProgressBar
{
  id: thin_progress_bar

  readonly property bool moving: indeterminate && visible && Qt.application.state === Qt.ApplicationActive && !theme.reducedMotion

  /** The track, over whatever the bar lies on: pale, yet 3:1 or more from the part done. */
  readonly property color trackColor: Qt.alpha( theme.accentColor, 0.25 )

  implicitWidth: 120
  implicitHeight: 6

  background: Rectangle
  {
    radius: height / 2
    color: thin_progress_bar.trackColor
  }

  contentItem: Item
  {
    clip: true

    Rectangle
    {
      objectName: "thinProgressDone"
      visible: !thin_progress_bar.indeterminate && width > 0
      x: thin_progress_bar.mirrored ? parent.width - width : 0
      // Never narrower than its round ends: a start is seen as one.
      width: thin_progress_bar.position > 0 ? Math.max( height, thin_progress_bar.position * parent.width ) : 0
      height: parent.height
      radius: height / 2
      color: theme.accentColor
    }

    Rectangle
    {
      id: running_piece
      objectName: "thinProgressRunning"
      visible: thin_progress_bar.moving
      width: parent.width * 0.3
      height: parent.height
      radius: height / 2
      color: theme.accentColor

      XAnimator
      {
        target: running_piece
        running: thin_progress_bar.moving && running_piece.width > 0
        loops: Animation.Infinite
        duration: 1400
        easing.type: Easing.InOutQuad
        from: -running_piece.width
        to: running_piece.parent ? running_piece.parent.width : 0
      }
    }
  }
}
