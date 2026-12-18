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

// What the Users list says of a search, under the filters, in three states:
// - **searching**: somebody asked for it. Who is online and who was found
//   so far, about how long is left, a bar that advances with the addresses
//   asked, and a cross that stops it.
// - **finished**: whom it found -- gone by itself after some seconds -- or
//   nobody, which stays until closed and offers the two ways on: a farther
//   search, where there is farther to go, and adding the person by hand.
// - **moving**: BeeBEEP looks by itself (a start, another network, the app
//   back in front): the bar only moves, no measure and no end are said.
//
// **The bar never lies**: its measure is Core's, addresses asked over
// addresses to ask, and an indeterminate bar where there is none.
//
// A screen reader hears the start and the end, never each step; the bar
// carries its value for whoever goes and reads it. With less motion asked
// of the system, the bar that only moves is not drawn: the words say it.
Rectangle
{
  id: search_banner

  /** "searching", "finished", "moving", or empty: nothing to say. */
  property string phase
  property int permille: -1
  property int secondsLeft: -1
  property int onlineCount: 0
  property int foundCount: 0
  property int addressesAsked: 0
  property bool canSearchFarther: false

  signal stopRequested()
  signal closeRequested()
  signal searchFartherRequested()
  signal addUserRequested()

  readonly property bool finished: phase === "finished"
  readonly property bool measured: phase === "searching" && permille >= 0

  readonly property string title: !finished ? qsTr( "Searching for users" )
    : foundCount > 0 ? qsTr( "Search finished: %n user(s) found", "", foundCount )
    : onlineCount > 0 ? qsTr( "Search finished: nobody else found" )
    : qsTr( "Search finished: nobody found" )

  readonly property string facts:
  {
    const parts = []
    if( onlineCount > 0 || !finished )
      parts.push( qsTr( "%n online", "", onlineCount ) )
    if( phase === "searching" && foundCount > 0 )
      //: How many people a running search has found so far, after how many are online: "5 online · 2 found".
      parts.push( qsTr( "%n found", "", foundCount ) )
    if( finished && addressesAsked > 0 )
      //: How many network addresses a finished search asked.
      parts.push( qsTr( "%n address(es) asked", "", addressesAsked ) )
    if( timeLeft.length > 0 )
      parts.push( timeLeft )
    return parts.join( " · " )
  }

  readonly property string timeLeft: phase !== "searching" || secondsLeft <= 0 ? ""
    : secondsLeft < 60 ? qsTr( "About %n second(s) left", "", secondsLeft )
    : qsTr( "About %n minute(s) left", "", Math.round( secondsLeft / 60 ) )

  visible: phase.length > 0
  implicitHeight: visible ? content_column.implicitHeight + 20 : 0
  color: theme.infoBannerColor
  border.color: theme.infoBannerBorderColor
  border.width: visible ? 1 : 0

  Accessible.role: Accessible.Notification
  Accessible.name: [ title, facts ].filter( part => part.length > 0 ).join( ". " )

  onPhaseChanged: if( visible && phase !== "moving" ) Qt.callLater( sayIt )

  function sayIt()
  {
    if( search_banner.visible )
      search_banner.Accessible.announce( search_banner.Accessible.name, Accessible.Polite )
  }

  ColumnLayout
  {
    id: content_column
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.verticalCenter: parent.verticalCenter
    anchors.leftMargin: 12
    anchors.rightMargin: 4
    spacing: 6

    RowLayout
    {
      Layout.fillWidth: true
      spacing: 10

      // **Left out under 380**: there it would cost the words their one line.
      Icon
      {
        id: sign
        objectName: "searchBannerSign"
        visible: search_banner.width >= 380
        name: !search_banner.finished ? "person-search" : search_banner.foundCount > 0 ? "check" : "search"
        color: theme.accentColor
        Accessible.ignored: true
      }

      ColumnLayout
      {
        Layout.fillWidth: true
        spacing: 2

        PlainLabel
        {
          objectName: "searchBannerTitle"
          Layout.fillWidth: true
          text: search_banner.title
          color: theme.accentColor
          font.weight: Font.DemiBold
          wrapMode: Text.Wrap
        }

        PlainLabel
        {
          objectName: "searchBannerFacts"
          Layout.fillWidth: true
          visible: text.length > 0
          text: search_banner.facts
          color: theme.textSecondaryColor
          font.pointSize: theme.fontSizeCaption
          wrapMode: Text.Wrap
        }
      }

      IconButton
      {
        objectName: "searchBannerCross"
        Layout.alignment: Qt.AlignTop
        visible: search_banner.phase !== "moving" // nobody asked for that one: nothing to stop
        name: "close"
        text: search_banner.finished ? qsTr( "Close" ) : qsTr( "Stop searching" )
        onClicked: search_banner.finished ? search_banner.closeRequested() : search_banner.stopRequested()
      }
    }

    ThinProgressBar
    {
      objectName: "searchBannerBar"
      Layout.fillWidth: true
      Layout.rightMargin: 8
      // Still and empty while a search somebody asked for has no measure yet, if the system asks for less motion.
      visible: !search_banner.finished && ( search_banner.phase === "searching" || !theme.reducedMotion )
      from: 0
      to: 1000
      indeterminate: !search_banner.measured
      value: Math.max( 0, search_banner.permille )
      Accessible.name: search_banner.timeLeft.length > 0 ? search_banner.timeLeft : search_banner.title
    }

    // Nobody found: the two ways on, the likelier first, centred on the
    // banner: a pair side by side, or one under the other, both as wide as
    // the wider, where the pair does not fit. Tab follows that order.
    GridLayout
    {
      objectName: "searchBannerWays"

      readonly property real room: content_column.width - Layout.rightMargin

      Layout.fillWidth: false // its buttons fill it, never it the banner
      Layout.alignment: Qt.AlignHCenter
      Layout.rightMargin: 8 // what the column's own margins leave uneven
      Layout.maximumWidth: room
      columns: farther_button.implicitWidth + columnSpacing + add_user_button.implicitWidth <= room ? 2 : 1
      columnSpacing: 8
      rowSpacing: 0 // the buttons' own room for a finger parts them
      visible: search_banner.finished && search_banner.foundCount === 0

      ActionButton
      {
        id: farther_button
        objectName: "searchFartherButton"
        Layout.fillWidth: true
        visible: search_banner.canSearchFarther
        text: qsTr( "Search farther" )
        iconName: "search"
        onClicked: search_banner.searchFartherRequested()
      }

      ActionButton
      {
        id: add_user_button
        objectName: "searchBannerAddUserButton"
        Layout.fillWidth: true
        text: qsTr( "Add a user" )
        iconName: "person-add"
        onClicked: search_banner.addUserRequested()
      }
    }
  }
}
