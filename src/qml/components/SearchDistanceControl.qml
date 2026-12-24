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

// How far a search looks, under the button that starts it: the
// first-contact panel's "Search again" and the "+" screen's "Search".
// Three stops, Near, Medium and Far, each with about how long it takes
// from this network (firstContactController.searchSteps, worked out from
// the very addresses the search would announce to). The stop picked is
// remembered at once and is the next search's default; **picking starts
// nothing**: the button above does. While the chosen stop also looks in
// the networks next to ours, one line under it says so, plainly -- at a
// company, its IT department may notice.
//
// Shown by its parent only when a stop can reach further than Near
// (firstContactController.searchDistanceMatters): on a home /24 with the
// crossing forbidden by the administrator there is nothing to choose.
//
// **Radio buttons for the assistive tool**: each stop is named by its word,
// its time spoken as the description, checked when chosen; Tab reaches
// each in the visual order, Space or Enter picks it, the focus drawn only
// for the keyboard.
ColumnLayout
{
  id: search_distance_control

  readonly property int distance: firstContactController.searchDistance
  readonly property var steps: firstContactController.searchSteps
  readonly property var names: [ qsTr( "Near" ), qsTr( "Medium" ), qsTr( "Far" ) ]
  readonly property bool beyondOwnNetwork: steps[ distance ]?.beyondOwnNetwork ?? false
  /** False: the line under the stops is left to the page, which shows beyondLineText where it fits (a pinned control keeps its height). */
  property bool showsBeyondLine: true
  /** The line said while the chosen stop looks beyond our own network. */
  //: Names the settings 'Medium' and 'Far': use exactly their translations.
  readonly property string beyondLineText: qsTr( "Medium and Far also look in the networks next to yours. At a company, the IT department may notice: if in doubt, ask them first." )

  spacing: 6

  /** About how long, as the stop shows it: "~4s" under a minute, whole minutes after ("~2m"). */
  function shortDuration( seconds )
  {
    const rounded = seconds < 60 ? Math.max( 1, seconds ) : Math.round( seconds / 60 ) * 60
    //: About how long a search step takes; %1 the length ("4s", "2m").
    return qsTr( "~%1" ).arg( appController.compactDuration( rounded * 1000 ) )
  }

  /** The same, as a screen reader says it. */
  function spokenDuration( seconds )
  {
    if( seconds < 60 )
      return qsTr( "about %n second(s)", "", Math.max( 1, seconds ) )
    return qsTr( "about %n minute(s)", "", Math.round( seconds / 60 ) )
  }

  Rectangle
  {
    Layout.fillWidth: true
    implicitHeight: stops_row.implicitHeight + 4
    radius: 12
    color: theme.surfaceColor
    border.width: 1
    border.color: theme.dividerColor
    Accessible.role: Accessible.Grouping
    Accessible.name: qsTr( "How far to search" )

    RowLayout
    {
      id: stops_row
      anchors.fill: parent
      anchors.margins: 2
      spacing: 0

      Repeater
      {
        model: search_distance_control.names.length

        delegate: AbstractButton
        {
          id: stop

          required property int index

          readonly property bool chosen: index === search_distance_control.distance
          readonly property int seconds: search_distance_control.steps[ index ]?.seconds ?? 0

          objectName: "searchDistanceStop" + index
          Layout.fillWidth: true
          Layout.preferredWidth: 1 // three equal thirds, whatever their words
          implicitHeight: Math.max( theme.touchTargetSize, stop_column.implicitHeight + 12 )
          padding: 0
          checkable: true // its own state, the one Windows hears; the owner decides the choice, so a tap's own turn is undone
          onToggled: toggle()
          checked: stop.chosen
          focusPolicy: Qt.StrongFocus
          Accessible.role: Accessible.RadioButton
          Accessible.name: search_distance_control.names[ index ]
          Accessible.description: search_distance_control.spokenDuration( stop.seconds )
          Accessible.focusable: true
          Accessible.onPressAction: stop.clicked()
          Keys.onReturnPressed: stop.clicked()
          Keys.onEnterPressed: stop.clicked()
          onClicked: firstContactController.searchDistance = index

          background: Rectangle
          {
            radius: 10
            color: stop.chosen ? theme.accentSoftColor : ( stop.down ? theme.backgroundColor : "transparent" )
            border.width: stop.visualFocus ? 2 : 0
            border.color: theme.accentColor
          }

          contentItem: ColumnLayout
          {
            id: stop_column
            spacing: 0

            PlainLabel
            {
              Layout.fillWidth: true
              horizontalAlignment: Text.AlignHCenter
              wrapMode: Text.WordWrap
              text: search_distance_control.names[ stop.index ]
              font.weight: stop.chosen ? Font.Bold : Font.Medium
              color: stop.chosen ? theme.accentColor : theme.textPrimaryColor
              Accessible.ignored: true // the stop's name
            }

            PlainLabel
            {
              Layout.fillWidth: true
              horizontalAlignment: Text.AlignHCenter
              wrapMode: Text.WordWrap
              text: search_distance_control.shortDuration( stop.seconds )
              font.pointSize: theme.fontSizeCaption
              color: stop.chosen ? theme.accentColor : theme.textSecondaryColor
              Accessible.ignored: true // the stop's description
            }
          }
        }
      }
    }
  }

  PlainLabel
  {
    objectName: "searchDistanceBeyondLine"
    visible: search_distance_control.showsBeyondLine && search_distance_control.beyondOwnNetwork
    Layout.fillWidth: true
    Layout.preferredWidth: 0 // as wide as the stops: its one long line never widens the control
    horizontalAlignment: Text.AlignHCenter
    wrapMode: Text.WordWrap
    font.pointSize: theme.fontSizeCaption
    color: theme.textSecondaryColor
    text: search_distance_control.beyondLineText
  }
}
