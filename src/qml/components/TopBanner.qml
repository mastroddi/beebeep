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

// A state on top of every screen, for as long as it lasts: Offline, the data
// folder, low disk, connection problems, the console's program. Shell.qml
// stacks them in its top column, the most serious first. The text says the
// consequence in its own words (never a colour alone), wrapping whole; an
// optional second line, smaller and elided in the middle, names what it is
// about (a folder). The icon and the text are centred together while they
// fit on one line, and start at the edge once the text wraps.
// A banner that can lead somewhere useful is clickable -- a click, Enter or
// Space -- and announced as a button; the others are alert messages; each
// is announced politely as it appears. While
// it is the topmost item of the window it takes the top safe-area inset
// itself: anything below it reads zero there, so the inset is taken once.
// While other states are folded behind it, a "+N" chip at its end unfolds
// them (MoreStatesChip.qml, made only then).
Rectangle
{
  id: top_banner

  // Danger: red, text on accent; warning (the default): the warning pair.
  property bool danger: false
  property string iconName
  property string text
  property string detail
  // Read whole by a screen reader where the strip shows less.
  property string accessibleText: detail.length > 0 ? text + ": " + detail : text
  property bool clickable: false
  /** The states folded behind this one: the "+N" chip's N; 0, no chip. */
  property int moreStates: 0

  signal activated()

  readonly property real topInset: SafeArea.margins.top

  Layout.fillWidth: true
  Layout.preferredHeight: content_row.implicitHeight + 8 + topInset
  color: danger ? theme.dangerColor
       : ( activeFocus ? theme.warningBannerBorderColor : theme.warningBannerColor )
  activeFocusOnTab: clickable
  Accessible.role: clickable ? Accessible.Button : Accessible.AlertMessage
  Accessible.name: accessibleText
  Accessible.onPressAction: if( clickable ) top_banner.activated()
  Keys.onReturnPressed: if( clickable ) top_banner.activated()
  Keys.onEnterPressed: if( clickable ) top_banner.activated()
  Keys.onSpacePressed: if( clickable ) top_banner.activated()

  readonly property color foregroundColor: danger ? theme.textOnAccentColor : theme.textPrimaryColor

  // Said once to a screen reader each time it appears, politely: the focus
  // stays where the person is.
  function announceIfShown()
  {
    if( top_banner.visible )
      top_banner.Accessible.announce( top_banner.accessibleText, Accessible.Polite )
  }
  onVisibleChanged: announceIfShown()
  Component.onCompleted: announceIfShown()

  // The warning pair's border, under the strip; a danger strip focused by
  // Tab shows a ring in its text colour instead.
  Rectangle
  {
    visible: !top_banner.danger
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.bottom: parent.bottom
    height: 1
    color: theme.warningBannerBorderColor
  }

  Rectangle
  {
    visible: top_banner.danger && top_banner.activeFocus
    anchors.fill: parent
    anchors.topMargin: top_banner.topInset
    color: "transparent"
    border.color: top_banner.foregroundColor
    border.width: 2
  }

  RowLayout
  {
    id: content_row
    z: 1 // over the banner's own click: the chip takes its press, the words let theirs through
    anchors.top: parent.top
    anchors.topMargin: 4 + top_banner.topInset
    anchors.horizontalCenter: parent.horizontalCenter
    width: Math.min( implicitWidth, parent.width - 24 )
    spacing: 8

    Icon
    {
      Layout.alignment: Qt.AlignTop
      Layout.topMargin: 1
      visible: top_banner.iconName.length > 0
      name: top_banner.iconName
      size: 18
      color: top_banner.danger ? top_banner.foregroundColor : theme.warningColor
    }

    ColumnLayout
    {
      Layout.fillWidth: true
      spacing: 0

      PlainLabel
      {
        Layout.fillWidth: true
        text: top_banner.text
        color: top_banner.foregroundColor
        font.bold: true
        // Whole, never elided: a state cut short says less than its consequence.
        wrapMode: Text.WordWrap
        Accessible.ignored: true
      }

      PlainLabel
      {
        Layout.fillWidth: true
        visible: top_banner.detail.length > 0
        text: top_banner.detail
        color: top_banner.foregroundColor
        font.pixelSize: 12
        elide: Text.ElideMiddle
        Accessible.ignored: true
      }
    }

    Loader
    {
      objectName: "moreStatesChipLoader"
      Layout.alignment: Qt.AlignVCenter
      active: top_banner.moreStates > 0
      visible: active
      sourceComponent: MoreStatesChip
      {
        objectName: "moreStatesChip"
        count: top_banner.moreStates
        unfolded: topBars.statesUnfolded
        foregroundColor: top_banner.foregroundColor
        onClicked: topBars.toggleStates()
      }
    }
  }

  MouseArea
  {
    anchors.fill: parent
    enabled: top_banner.clickable
    cursorShape: Qt.PointingHandCursor
    onClicked: top_banner.activated()
  }
}
