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
import "../components"

// The splash (one design for both themes): the night-blue gradient under a
// faint honeycomb, the bee in a large cell of its own, the wordmark ("Bee"
// white, "BEEP" honey), the tagline, five small cells a honey light runs
// along, the encryption note, the version and the author credit.
// Main.qml lays it over the whole window on a cold start and fades it out
// when it says it is no longer up. Scales its artwork with the shorter
// window side so the same file serves a phone and a desktop window.
//
// **How long it stays is its own rule**: always minimumMs, the beat that
// lets the name register; past that only while it waits for the first
// person on the network, and never past maximumMs -- someone alone on a
// network must not pay more than that at every start. What it waits for
// is what the line under the loading cells says, so the wait is never
// unexplained. Once down it stays down, whoever comes and goes after.
Rectangle
{
  id: splash_screen

  /** A network is there to be searched: said by Main.qml when the first screen is the one with the people on it. */
  property bool searching: false

  /** The people found online so far. */
  property int onlineCount: 0

  property int minimumMs: 2000
  property int maximumMs: 4000

  /** Searching, and nobody found yet: the one reason to stay up past the minimum. */
  readonly property bool waiting: searching && onlineCount === 0

  /** Whether the splash is still to be shown. Set here, read by Main.qml. */
  property bool up: true

  readonly property bool wanted: minimum_timer.running || ( maximum_timer.running && waiting )
  onWantedChanged:
  {
    if( !splash_screen.wanted )
      splash_screen.up = false
  }

  Timer
  {
    id: minimum_timer
    objectName: "splashMinimumTimer"
    interval: splash_screen.minimumMs
    running: true
  }

  Timer
  {
    id: maximum_timer
    interval: splash_screen.maximumMs
    running: true
  }

  // Full size from a 375-wide window up, the narrowest phone iOS still
  // runs on, so the bee is the launch screen's own size on every iPhone.
  readonly property real scaleFactor: Math.min( 1, Math.min( width, height ) / 375 )

  // **Deliberately a fixed place for the bee, not one found from the texts
  // under it**: the bee's centre sits this far above the window's centre,
  // where iOS's launch screen draws it (its image is centred, the bee drawn
  // that far up in it), so the splash takes over without the bee moving.
  // A larger text size makes the wordmark taller below the bee, never the
  // bee higher, as long as the gaps and the cell can make room for it.
  readonly property real beeAboveCentre: 89

  // The room kept between the tagline and the bottom block, and between the
  // bee's cell and the wordmark, when there is room for them: more on a tall
  // window, so the parts read as separate things.
  readonly property real fullFooterGap: Math.max( 16, height * 0.06 )
  readonly property real fullBrandSpacing: 22 * scaleFactor

  // The bee's cell with its outer ring at full scale, corner to corner, the
  // cell inside the ring, the bee inside the cell; and the tightest cell
  // still around a full-size bee (the bee 72% of it).
  readonly property real fullBadgeSize: 264 * scaleFactor
  readonly property real fullCellSize: fullBadgeSize * 236 / 264
  readonly property real fullBeeSize: fullCellSize * 0.64
  readonly property real tightestCellSize: fullBeeSize / 0.72

  // How far the wordmark under a full-size cell at the bee's fixed place
  // would reach into the bottom block, every gap at full. A larger text size
  // makes both taller, and the room is given in this order: the gap above
  // the bottom block down to 16px, the cell's spacing above the wordmark down
  // to 10px, then the cell's lower half -- the ring closes on the cell and
  // the cell on the bee, which keeps its size and place. Only past that does
  // the bee rise.
  readonly property real shortfall: Math.max( 0, height / 2 - beeAboveCentre + fullBadgeSize / 2 + fullBrandSpacing
                                                 + wordmark_column.height + fullFooterGap - footer_column.y )
  readonly property real footerGap: Math.max( 16, fullFooterGap - shortfall )
  readonly property real brandSpacing: Math.max( 10, fullBrandSpacing - Math.max( 0, shortfall - ( fullFooterGap - 16 ) ) )
  readonly property real cellGive: Math.max( 0, shortfall - ( fullFooterGap - 16 ) - ( fullBrandSpacing - 10 ) )

  // The badge actually drawn: closed on the bee as far as the text needs,
  // and never more than the room left above the footer once the wordmark
  // has its own -- on a short window (a landscape phone, the 320px floor)
  // it shrinks further, the bee with it, so nothing overlaps or leaves the
  // window. The ring shows only while it still stands clear of the cell.
  readonly property real badgeSize: Math.max( 0, Math.min( Math.max( tightestCellSize, fullBadgeSize - 2 * cellGive ),
                                                           footer_column.y - 16 - footerGap - brand_column.spacing - wordmark_column.height ) )
  readonly property bool badgeHasRing: badgeSize >= fullCellSize + 6
  readonly property real cellSize: Math.min( fullCellSize, badgeSize )
  readonly property real beeSize: Math.min( fullBeeSize, cellSize * 0.72 )

  // The text never comes closer than this to the window's sides.
  readonly property real textWidth: Math.max( 0, width - 32 )

  gradient: Gradient
  {
    GradientStop { position: 0.0; color: theme.splashTopColor }
    GradientStop { position: 1.0; color: theme.splashBottomColor }
  }

  // The comb leaves a hole where the bee's cell is, and lights no cell
  // against the cell or behind the wordmark.
  Honeycomb
  {
    objectName: "splashHoneycomb"
    anchors.fill: parent
    lineColor: theme.splashCombColor
    litColor: theme.splashHoneyColor
    holeCenter: Qt.point( brand_column.x + badge.x + badge.width / 2, brand_column.y + badge.y + badge.height / 2 )
    holeRadius: splash_screen.badgeSize / 2
    quietArea: Qt.rect( brand_column.x + wordmark_column.x, brand_column.y + wordmark_column.y,
                        wordmark_column.width, wordmark_column.height )
  }

  Column
  {
    id: brand_column
    anchors.horizontalCenter: parent.horizontalCenter
    // The bee at its fixed place, but never the column down into the bottom
    // block: on a short window it rises just enough to clear it, with the
    // cell shrinking so the whole column still fits.
    y: Math.min( splash_screen.height / 2 - splash_screen.beeAboveCentre - splash_screen.badgeSize / 2,
                 footer_column.y - splash_screen.footerGap - brand_column.height )
    spacing: splash_screen.brandSpacing

    Item
    {
      id: badge
      objectName: "splashBadge"
      anchors.horizontalCenter: parent.horizontalCenter
      width: splash_screen.badgeSize
      height: width

      Hexagon
      {
        objectName: "splashBadgeRing"
        anchors.fill: parent
        visible: splash_screen.badgeHasRing
        borderColor: Qt.alpha( theme.splashHoneyColor, 0.4 )
        borderWidth: 1.5
      }

      Hexagon
      {
        anchors.centerIn: parent
        width: splash_screen.cellSize
        height: width
        color: theme.splashCellColor
        borderColor: theme.splashHoneyColor
        borderWidth: splash_screen.badgeHasRing ? 3 : 2
      }

      Image
      {
        objectName: "splashBee"
        anchors.centerIn: parent
        width: splash_screen.beeSize
        height: width
        source: "qrc:/icons/beebeep-dark.svg"
        sourceSize: Qt.size( width * Screen.devicePixelRatio, width * Screen.devicePixelRatio )
        fillMode: Image.PreserveAspectFit
        Accessible.ignored: true
      }
    }

    Column
    {
      id: wordmark_column
      objectName: "splashWordmark"
      anchors.horizontalCenter: parent.horizontalCenter
      spacing: 6

      Row
      {
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 0

        Label
        {
          textFormat: Text.PlainText
          text: "Bee"
          font.pointSize: theme.fontSizeTitle + 12 * splash_screen.scaleFactor
          font.bold: true
          font.letterSpacing: -0.5
          color: theme.splashTextColor
        }

        Label
        {
          textFormat: Text.PlainText
          text: "BEEP"
          font.pointSize: theme.fontSizeTitle + 12 * splash_screen.scaleFactor
          font.bold: true
          font.letterSpacing: -0.5
          color: theme.splashHoneyColor
        }
      }

      // The tagline at its own size, to know how much a narrow window (or
      // a longer translation) has to shrink it.
      TextMetrics
      {
        id: tagline_metrics
        font.family: tagline_label.font.family
        font.pointSize: theme.fontSizeBody
        font.letterSpacing: 0.2
        text: tagline_label.text
      }

      Label
      {
        id: tagline_label
        objectName: "splashTagline"
        textFormat: Text.PlainText
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min( implicitWidth, splash_screen.textWidth )
        text: qsTr( "Private messaging on your own network" )
        color: theme.splashMutedTextColor
        // Shrinks to stay on one line inside the window, down to a size
        // still readable; past that it is cut with an ellipsis.
        font.pointSize: Math.max( theme.fontSizeCaption - 2,
                                  theme.fontSizeBody * Math.min( 1, splash_screen.textWidth / Math.max( 1, tagline_metrics.advanceWidth ) ) )
        font.letterSpacing: 0.2
        elide: Text.ElideRight
      }
    }
  }

  Column
  {
    id: footer_column
    objectName: "splashFooter"
    anchors.horizontalCenter: parent.horizontalCenter
    anchors.bottom: parent.bottom
    // Clear of the home indicator / gesture handle on an edge-to-edge
    // phone window; zero on the desktop.
    anchors.bottomMargin: 26 + splash_screen.SafeArea.margins.bottom
    spacing: 14

    // Five small cells and a light running along them: the cell at its
    // head in full honey, the two behind it each fainter, from the first
    // cell until the last has gone dark again, then from the start. A
    // sign that the program is starting, not a measure of anything; the
    // line under them says what is going on meanwhile.
    Column
    {
      anchors.horizontalCenter: parent.horizontalCenter
      spacing: 8

      Row
      {
        id: loading_cells
        objectName: "splashLoadingCells"
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 8

        // Where the head is: 0 to 4 on a cell, 5 and 6 past the last one
        // while its tail leaves.
        property real progress: 0
        readonly property int head: Math.floor( progress )

        NumberAnimation on progress
        {
          from: 0
          to: 7
          duration: 1050
          loops: Animation.Infinite
          running: splash_screen.visible
        }

        Repeater
        {
          model: 5

          Item
          {
            id: loading_cell

            required property int index

            // How many cells behind the head this one is.
            readonly property int behind: loading_cells.head - index

            width: 12
            height: 14

            Hexagon
            {
              anchors.fill: parent
              borderColor: Qt.alpha( theme.splashMutedTextColor, 0.4 )
              borderWidth: 1.2
            }

            Hexagon
            {
              anchors.fill: parent
              color: theme.splashHoneyColor
              borderColor: theme.splashHoneyColor
              borderWidth: 1.2
              opacity: loading_cell.behind === 0 ? 1 : loading_cell.behind === 1 ? 0.55 : loading_cell.behind === 2 ? 0.3 : 0

              Behavior on opacity { NumberAnimation { duration: 120 } }
            }
          }
        }
      }

      // What is going on while the splash is up: the network searched for
      // people, then how many were found. Its line keeps its height when it
      // has nothing to say, so nothing moves when it speaks; a short window
      // has no room for it and keeps the cells alone.
      PlainLabel
      {
        objectName: "splashStatus"
        anchors.horizontalCenter: parent.horizontalCenter
        visible: splash_screen.height >= 420
        width: Math.min( implicitWidth, splash_screen.textWidth )
        text: splash_screen.onlineCount > 0 ? qsTr( "%n online user(s)", "", splash_screen.onlineCount )
            : splash_screen.searching ? qsTr( "Looking for other users on this network…" )
            : " "
        font.pointSize: theme.fontSizeCaption
        color: theme.splashMutedTextColor
        elide: Text.ElideRight
        Accessible.ignored: !splash_screen.searching && splash_screen.onlineCount === 0
      }

    }

    // The lines below wrap within the window at the largest text sizes a
    // system offers, never past its sides.
    Row
    {
      anchors.horizontalCenter: parent.horizontalCenter
      spacing: 6

      Icon
      {
        id: lock_icon
        anchors.verticalCenter: parent.verticalCenter
        name: "lock"
        size: 13
        color: theme.splashMutedTextColor
        Accessible.ignored: true
      }

      Label
      {
        objectName: "splashEncrypted"
        textFormat: Text.PlainText
        anchors.verticalCenter: parent.verticalCenter
        width: Math.min( implicitWidth, Math.max( 0, splash_screen.textWidth - lock_icon.width - 6 ) )
        text: qsTr( "Encrypted · No server" )
        font.pointSize: theme.fontSizeCaption
        color: theme.splashMutedTextColor
        wrapMode: Text.WordWrap
        horizontalAlignment: Text.AlignHCenter
      }
    }

    // "Version" in the color of the lines around it, the number alone in
    // honey: it is the one thing on the splash that changes.
    Label
    {
      objectName: "splashVersion"
      anchors.horizontalCenter: parent.horizontalCenter
      width: Math.min( implicitWidth, splash_screen.textWidth )
      wrapMode: Text.WordWrap
      horizontalAlignment: Text.AlignHCenter
      textFormat: Text.StyledText // styled: our own words and version
      text: qsTr( "Version %1" ).arg( "<b><font color=\"" + theme.splashHoneyColor + "\">" + Qt.application.version + "</font></b>" )
      font.pointSize: theme.fontSizeCaption
      color: theme.splashMutedTextColor
      Accessible.name: qsTr( "Version %1" ).arg( Qt.application.version )
    }

    // The author credit, last like a sign-off: a small muted "Developed by"
    // over the name, set larger and in the wordmark's own white.
    Column
    {
      anchors.horizontalCenter: parent.horizontalCenter
      topPadding: 6
      spacing: 2

      Label
      {
        textFormat: Text.PlainText
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min( implicitWidth, splash_screen.textWidth )
        wrapMode: Text.WordWrap
        horizontalAlignment: Text.AlignHCenter
        text: qsTr( "Developed by" )
        font.pointSize: theme.fontSizeCaption
        color: theme.splashMutedTextColor
      }

      Label
      {
        objectName: "splashAuthor"
        textFormat: Text.PlainText
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min( implicitWidth, splash_screen.textWidth )
        wrapMode: Text.WordWrap
        horizontalAlignment: Text.AlignHCenter
        text: "Marco Mastroddi" // a proper name, never translated
        font.pointSize: theme.fontSizeBody + 3
        font.bold: true
        color: theme.splashTextColor
      }
    }
  }
}
