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

// A row of mutually exclusive filter pills ("All / Unread / Groups"):
// the selected one on theme.accentSoftColor in the accent, the others
// outlined. One index of state, no model of its own -- the owning
// screen maps currentIndex to whatever it filters on. **A Flickable, not
// a bare Row**: five pills (the Users screen's) outgrow a phone's width,
// so the row scrolls sideways when, and only when, it does not fit.
//
// **Deliberately as tall as the pill, the tap taller** (the
// band around the pills was mostly empty): the row is the pill and 2 px of air
// above and below; each pill's item keeps theme.touchTargetSize, so the
// Flickable that holds them is taller than the row and its tap reaches past the
// row's edges -- into the padding the parent keeps around it, never over what
// lies beyond, as Material's chips. Clipped only by the Flickable, for the
// sideways scroll: the root clips nothing, or the reach would get no taps.
Item
{
  id: filter_pills

  /** Pill labels, in order. */
  property var labels: []
  property int currentIndex: 0

  /** The pill drawn, as tall as each pill's own (taller only with the largest text sizes). */
  readonly property real pillHeight: pills_repeater.count > 0 && pills_repeater.itemAt( 0 ) ? pills_repeater.itemAt( 0 ).pillHeight : 32
  /** The air above and below the pill, inside the row. */
  readonly property real pillAir: 2
  /** How far each pill's tap reaches past the row, above and below: what its touch target needs beyond the row. */
  readonly property real tapReach: Math.max( 0, ( pills_flick.height - filter_pills.height ) / 2 )

  property alias contentX: pills_flick.contentX
  readonly property alias contentWidth: pills_flick.contentWidth
  readonly property alias interactive: pills_flick.interactive

  Layout.fillWidth: true
  implicitWidth: pills_row.implicitWidth
  implicitHeight: filter_pills.pillHeight + 2 * filter_pills.pillAir

  // **Right to left, the start is the right end**: the Row mirrors its order (the first pill rightmost) but a
  // Flickable's contentX does not, so the row is laid at the right edge when it fits and shown from its end when not.
  readonly property bool mirrored: filter_pills.LayoutMirroring.enabled
  function showStart()
  {
    filter_pills.contentX = filter_pills.mirrored ? Math.max( 0, filter_pills.contentWidth - filter_pills.width ) : 0
  }
  onWidthChanged: showStart()
  onContentWidthChanged: showStart()
  onMirroredChanged: showStart()

  /** The farthest the row scrolls: 0 while it fits. */
  readonly property real maximumContentX: Math.max( 0, contentWidth - width )
  /** Pills hidden past the left edge, or past the right one: where an edge fade would show that the row scrolls. */
  readonly property bool hiddenLeft: contentX > 0.5
  readonly property bool hiddenRight: contentX < maximumContentX - 0.5

  /** How wide an edge's fade is. */
  readonly property real fadeWidth: 24

  /**
   * Scrolls the least that shows item -- a pill, its outline and focus ring whole -- clear of the fade past it: the
   * fade's width and a little more where pills still hide beyond, the row's very end where none do (no fade there).
   */
  function bringIntoView( item )
  {
    const room = filter_pills.fadeWidth + 4
    const left = pills_row.x + item.x + item.leftInset
    const right = pills_row.x + item.x + item.width - item.rightInset
    if( left - room < filter_pills.contentX )
      filter_pills.contentX = Math.max( 0, left - room )
    else if( right + room > filter_pills.contentX + filter_pills.width )
      filter_pills.contentX = Math.min( filter_pills.maximumContentX, right + room - filter_pills.width )
  }

  // **A computer's wheel scrolls the row sideways** while it does not fit: a Flickable takes only the wheel along its
  // own direction, so a mouse's vertical wheel did nothing over it. A sideways turn (a touchpad's swipe) stays the
  // Flickable's own; down goes toward the row's end, the left one in a right-to-left layout.
  WheelHandler
  {
    objectName: "filterPillsWheel"
    target: null
    enabled: filter_pills.interactive
    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
    onWheel: ( wheel ) =>
    {
      if( wheel.angleDelta.x !== 0 || wheel.pixelDelta.x !== 0 )
      {
        wheel.accepted = false
        return
      }
      const step = wheel.pixelDelta.y !== 0 ? wheel.pixelDelta.y : wheel.angleDelta.y / 120 * 48
      const toward_end = filter_pills.mirrored ? step : -step
      filter_pills.contentX = Math.max( 0, Math.min( filter_pills.maximumContentX, filter_pills.contentX + toward_end ) )
    }
  }

  Flickable
  {
    id: pills_flick
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.verticalCenter: parent.verticalCenter
    height: pills_row.implicitHeight
    contentWidth: pills_row.implicitWidth
    contentHeight: pills_row.implicitHeight
    flickableDirection: Flickable.HorizontalFlick
    boundsBehavior: Flickable.StopAtBounds
    interactive: contentWidth > width
    clip: true

    Row
    {
      id: pills_row
      x: filter_pills.mirrored ? Math.max( 0, filter_pills.width - implicitWidth ) : 0
      spacing: 8

      Repeater
      {
        id: pills_repeater
        model: filter_pills.labels

        delegate: AbstractButton
        {
          id: pill

          required property int index
          required property string modelData

          readonly property bool selected: index === filter_pills.currentIndex

          readonly property real pillWidth: pill_label.implicitWidth + 28
          // 32, or taller with the system's largest text sizes: never clipped.
          readonly property real pillHeight: Math.max( 32, Math.ceil( pill_label.implicitHeight ) + 8 )

          checkable: true // its own state, the one Windows hears; the owner decides the choice, so a tap's own turn is undone
          checked: pill.selected
          onToggled: toggle()
          padding: 0
          // The pill drawn stays as it is; the tap reaches the platform's
          // minimum around it, as Material's own chips (insets, not a bigger pill).
          implicitWidth: Math.max( theme.touchTargetSize, pillWidth )
          implicitHeight: Math.max( theme.touchTargetSize, pillHeight )
          leftInset: ( width - pillWidth ) / 2
          rightInset: ( width - pillWidth ) / 2
          topInset: ( height - pillHeight ) / 2
          bottomInset: ( height - pillHeight ) / 2
          onClicked: filter_pills.currentIndex = index

          objectName: "filterPill" + index
          // Named by its label, its choice said as a state, not by colour alone.
          text: modelData
          Accessible.role: Accessible.Button // one of several, never the check box Qt makes of a checkable button
          Accessible.name: modelData
          focusPolicy: Qt.StrongFocus
          // Tab to a pill out of view brings it in, its outline and focus ring whole.
          onActiveFocusChanged: if( activeFocus ) filter_pills.bringIntoView( pill )

          background: Rectangle
          {
            objectName: "filterPillBackground"
            radius: height / 2
            color: pill.selected ? theme.accentSoftColor : ( pill.down ? theme.backgroundColor : theme.surfaceColor )
            // The keyboard's focus: the outline twice as thick, in the accent, as a focused ActionButton's.
            border.width: pill.visualFocus ? 2 : 1
            border.color: pill.visualFocus ? theme.accentColor : pill.selected ? theme.accentSoftColor : theme.dividerColor
          }

          contentItem: PlainLabel
          {
            id: pill_label
            text: pill.modelData
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            font.pointSize: theme.fontSizeCaption
            font.weight: Font.DemiBold
            color: pill.selected ? theme.accentColor : theme.textSecondaryColor
          }
        }
      }
    }

  }

  /** The colour the row sits on, where its edges fade: the page's background unless the parent says otherwise. */
  property color fadeColor: theme.backgroundColor

  // **An edge fades while pills hide past it**, so the row shows it scrolls before anyone tries: over the Flickable,
  // not in its content, and decoration only -- taps pass through, and the cut pill stays the other sign. By side,
  // not by start and end: in a mirrored layout the row's pixels hide on the same sides as the properties say.
  Rectangle
  {
    objectName: "filterPillsFadeLeft"
    parent: filter_pills
    z: 1
    enabled: false
    visible: filter_pills.hiddenLeft
    x: 0
    width: filter_pills.fadeWidth
    height: filter_pills.height
    gradient: Gradient
    {
      orientation: Gradient.Horizontal
      GradientStop { position: 0.0; color: filter_pills.fadeColor }
      GradientStop { position: 1.0; color: Qt.rgba( filter_pills.fadeColor.r, filter_pills.fadeColor.g, filter_pills.fadeColor.b, 0 ) }
    }
  }
  Rectangle
  {
    objectName: "filterPillsFadeRight"
    parent: filter_pills
    z: 1
    enabled: false
    visible: filter_pills.hiddenRight
    x: filter_pills.width - width
    width: filter_pills.fadeWidth
    height: filter_pills.height
    gradient: Gradient
    {
      orientation: Gradient.Horizontal
      GradientStop { position: 0.0; color: Qt.rgba( filter_pills.fadeColor.r, filter_pills.fadeColor.g, filter_pills.fadeColor.b, 0 ) }
      GradientStop { position: 1.0; color: filter_pills.fadeColor }
    }
  }
}
