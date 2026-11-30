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

// A voice note's waveform. Draws the sender-computed bars
// (ChatMessageAttachment::waveform, 0-255 each) as rounded vertical bars
// centered on the middle line, resampled to however many fit the current
// width; an empty `bars` (a note sent without one) draws flat
// minimum-height bars, never an invented shape.
//
// **Two identical bar rows, the played one clipped**: the unplayed row
// underneath, the played-color row on top inside an Item whose width is
// progress * width with clip on -- playback only ever moves that one
// width, never recolors each bar per position tick. The playhead dot
// sits on top at the same x, WhatsApp-style (no separate slider).
//
// A press or drag anywhere seeks: the dot follows the finger while
// dragging, and seekRequested() fires once, on release. A drag starting
// here belongs to the waveform (a MouseArea above MessageBubble.qml's own
// swipe_area claims the press), while a mostly vertical one is still
// stolen by the ListView as a scroll. A long press or a right-click emits
// contextMenuRequested() instead of seeking: this MouseArea sits above
// MessageBubble.qml's own right-click TapHandler and long-press
// swipe_area, so without it the bubble's menu would be unreachable from
// the waveform.
Item
{
  id: voice_waveform

  /** The bars, each 0-255 -- a JS array or a QVariantList of ints. */
  property var bars: []
  /** Played fraction, 0-1. */
  property real progress: 0
  property color playedColor: theme.voiceWaveformPlayedColor
  property color unplayedColor: theme.voiceWaveformUnplayedColor
  property bool showKnob: true
  property bool interactive: true

  readonly property bool dragging: seek_area.pressed && !seek_area.heldDown
  readonly property real shownProgress: dragging ? seek_area.dragFraction : Math.max( 0, Math.min( 1, progress ) )

  signal seekRequested( real fraction )
  signal contextMenuRequested()

  readonly property int barWidth: 3
  readonly property int barGap: 2
  readonly property int minBarHeight: 3
  readonly property int knobSize: 12

  // One entry per drawn bar, as a 0-1 level: the loudest source bar in
  // each even slice (or the nearest one, when stretching fewer bars).
  // **None while hidden**: every bubble holds a waveform, a voice note's
  // or not, and a chat opening made sixty bars for each text message.
  readonly property var levels:
  {
    if( !voice_waveform.visible )
      return [];
    const count = Math.max( 1, Math.floor( ( width + barGap ) / ( barWidth + barGap ) ) );
    const source = bars ? bars : [];
    const source_count = source.length;
    const result = new Array( count );
    for( let i = 0; i < count; ++i )
    {
      if( source_count === 0 )
      {
        result[ i ] = 0;
        continue;
      }
      const first = Math.floor( i * source_count / count );
      const end = Math.max( first + 1, Math.floor( ( i + 1 ) * source_count / count ) );
      let peak = 0;
      for( let j = first; j < end && j < source_count; ++j )
        peak = Math.max( peak, source[ j ] );
      result[ i ] = peak / 255;
    }
    return result;
  }

  implicitHeight: 26

  // A time axis runs along the reading direction, right to left under a
  // right-to-left layout -- bars, played part, knob and seeking alike, as
  // a Slider does. **Deliberately one flip of the whole item** instead of
  // mirroring its parts: the Rows would mirror under LayoutMirroring but
  // the played clip, the knob's x and the seek fraction would not. Inside,
  // everything is laid out left to right; the transform flips the drawing
  // and maps the mouse back, so fractionAt() stays correct.
  LayoutMirroring.enabled: false
  LayoutMirroring.childrenInherit: true
  transform: Scale
  {
    origin.x: voice_waveform.width / 2
    xScale: Qt.application.layoutDirection === Qt.RightToLeft ? -1 : 1
  }

  component BarRow: Row
  {
    id: bar_row

    property color barColor

    spacing: voice_waveform.barGap
    height: voice_waveform.height

    Repeater
    {
      model: voice_waveform.levels

      delegate: Rectangle
      {
        required property var modelData

        anchors.verticalCenter: parent.verticalCenter
        width: voice_waveform.barWidth
        height: Math.max( voice_waveform.minBarHeight, modelData * voice_waveform.height )
        radius: width / 2
        color: bar_row.barColor
      }
    }
  }

  BarRow
  {
    barColor: voice_waveform.unplayedColor
  }

  Item
  {
    width: voice_waveform.shownProgress * voice_waveform.width
    height: voice_waveform.height
    clip: true

    BarRow
    {
      barColor: voice_waveform.playedColor
    }
  }

  Rectangle
  {
    visible: voice_waveform.showKnob
    width: voice_waveform.knobSize
    height: voice_waveform.knobSize
    radius: width / 2
    anchors.verticalCenter: parent.verticalCenter
    x: Math.max( 0, Math.min( voice_waveform.width - width, voice_waveform.shownProgress * voice_waveform.width - width / 2 ) )
    color: voice_waveform.playedColor
  }

  MouseArea
  {
    id: seek_area
    anchors.fill: parent
    // A few px of extra vertical reach: the bars are thin targets.
    anchors.topMargin: -6
    anchors.bottomMargin: -6
    enabled: voice_waveform.interactive
    acceptedButtons: Qt.LeftButton | Qt.RightButton

    property real dragFraction: 0
    property bool heldDown: false

    function fractionAt( x )
    {
      return voice_waveform.width > 0 ? Math.max( 0, Math.min( 1, x / voice_waveform.width ) ) : 0;
    }

    onPressed: ( mouse ) =>
    {
      if( mouse.button === Qt.RightButton )
      {
        seek_area.heldDown = true;
        voice_waveform.contextMenuRequested();
        return;
      }
      seek_area.heldDown = false;
      seek_area.dragFraction = seek_area.fractionAt( mouse.x );
    }
    onPositionChanged: ( mouse ) => seek_area.dragFraction = seek_area.fractionAt( mouse.x )
    onReleased: ( mouse ) =>
    {
      if( !seek_area.heldDown )
        voice_waveform.seekRequested( seek_area.fractionAt( mouse.x ) );
    }
    onPressAndHold:
    {
      seek_area.heldDown = true;
      voice_waveform.contextMenuRequested();
    }
  }
}
