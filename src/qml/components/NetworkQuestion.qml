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
import "NetworkColors.js" as NetworkColors

// The network question, the same wherever it is asked: the welcome's
// second step (FirstRunScreen.qml) and the page a network joined later
// opens (NetworkQuestionScreen.qml), one page per network. **The network
// is the protagonist**: a hexagon with its kind's icon, its name large,
// its address range small -- each page in its own colour, so even without
// reading it is another network. **The question is about the use of
// BeeBEEP, never about the person or the past**: "Where are you using
// BeeBEEP?", and two places, both visible, one tap each, in place of the
// words public and private: somewhere you trust makes the network private,
// a public place public; their examples say what each means. The way out
// is small: "Later", and the caption says that an unanswered network
// counts as public.
//
// The answer is seen taken: the picked place's tile turns green with a
// check for a moment before answered() goes out. In the welcome (`welcome`)
// it is the second step: "Back" at the top left beside the counter, every
// answer starting BeeBEEP. The question only
// answers -- answered( "Private" | "Public" ) or putOff() -- the caller
// applies it and moves on. Everything fits a 360 x 640 phone; past that
// (a larger text, a short window) the page scrolls above its ways out,
// pinned at the bottom, a visible scroll bar on a desktop while it
// overflows.
Item
{
  id: network_question

  /** The welcome's second step: Back beside the counter, the counter's cells in one colour. */
  property bool welcome: false
  /** The words of the counter at the top ("Network 2 of 3"); hidden with fewer than two steps. */
  property string stepText
  property int stepIndex: 0
  /** For each step, whether it is done -- the counter's hexagons. */
  property var stepsDone: []
  /** The page's colour: its place among the networks asked (NetworkColors.js). */
  property int colorIndex: 0
  /** "wifi", "cable" or "other": the hexagon's icon. */
  property string networkKind
  /** The network's name, large; the hexagon and the name hidden while empty. */
  property string networkName
  /** The address range, small in a pill; hidden while empty. */
  property string networkRange
  /** The place tapped, from 0, while its check shows; -1 for none. */
  property int pickedIndex: -1
  /** What the places answer, in their order. */
  readonly property var placeCategories: [ "Private", "Public" ]

  /** One sentence under the ways on, about what follows the answer; empty for none. */
  property string note: ""

  signal answered( string category )
  signal putOff()
  /** The welcome's Back: to its first step. */
  signal backRequested()

  /** The room a page keeps free below its content before its top item shrinks: the welcome's check asks the same. */
  readonly property int fitSlack: 12
  /** A desktop shows its scroll bar while the page overflows; a phone scrolls by touch. */
  readonly property bool isMobile: Qt.platform.os === "android" || Qt.platform.os === "ios"

  implicitHeight: page_column.implicitHeight + page_column.anchors.topMargin + page_column.anchors.bottomMargin + ways_bar.height

  /** Back to a page with nothing tapped: the same page shown for another network. */
  function reset()
  {
    pick_timer.stop()
    network_question.pickedIndex = -1
    flickable.contentY = 0
  }

  /**
   * The hexagon large while the page fits with it, its slack kept; smaller only when it would not (a long language, a
   * short window). **Deliberately set, never bound, and measured at the large size**: the column's height grows with
   * the hexagon, so a small one's room is added back -- the measure does not move with the choice -- and it is read
   * after the layout settled (the column's own height changed), never inside a binding that would loop.
   */
  function fitTheHexagon()
  {
    const added_back = comb.large || !comb.parent.visible ? 0 : comb.largeHeight - comb.smallHeight
    const needed = page_column.implicitHeight + page_column.anchors.topMargin + page_column.anchors.bottomMargin + added_back
    comb.large = needed + network_question.fitSlack <= flickable.height
  }

  Connections
  {
    target: page_column
    function onImplicitHeightChanged() { Qt.callLater( network_question.fitTheHexagon ) }
  }

  Connections
  {
    target: flickable
    function onHeightChanged() { Qt.callLater( network_question.fitTheHexagon ) }
  }

  /** The hexagon's small snap as the page comes in. */
  function pop()
  {
    if( !theme.reducedMotion ) // the system asks for reduced motion: no pop, no check delay beyond the colour
      pop_animation.restart()
  }

  /** A place tapped: its check, then the answer. */
  function pick( index )
  {
    if( network_question.pickedIndex >= 0 )
      return
    network_question.pickedIndex = index
    pick_timer.restart()
  }

  Timer
  {
    id: pick_timer
    interval: 420
    onTriggered: network_question.answered( network_question.placeCategories[ network_question.pickedIndex ] )
  }

  Flickable
  {
    id: flickable
    anchors.top: parent.top
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.bottom: ways_bar.top
    contentWidth: width
    contentHeight: Math.max( height, page_column.implicitHeight + page_column.anchors.topMargin + page_column.anchors.bottomMargin )
    boundsBehavior: Flickable.StopAtBounds
    clip: true

    ScrollBar.vertical: PageScrollBar
    {
      objectName: "networkQuestionScrollBar"
      flickable: flickable
    }

    ColumnLayout
    {
      id: page_column
      // At most a readable width, centred; its own height, from the top. **Deliberately no filler below the places**:
      // the ways out are pinned outside the flickable, and a filler would add one spacing to the height the page
      // needs, 20 px of scroll for nothing on a page that only just does not fit.
      width: Math.min( flickable.width - 32, 560 )
      x: ( flickable.width - width ) / 2
      anchors.top: parent.top
      anchors.topMargin: 12
      anchors.bottomMargin: 10
      // Room between the counter, the network, the question and the places (two places, not crowded).
      spacing: 20

      // The counter, centred; in the welcome Back at its left, on the same line.
      Item
      {
        Layout.fillWidth: true
        visible: network_question.welcome || network_question.stepsDone.length > 1
        implicitHeight: Math.max( welcome_back.visible ? welcome_back.implicitHeight : 0, step_counter.implicitHeight )

        ActionButton
        {
          id: welcome_back
          objectName: "networkQuestionBack"
          anchors.left: parent.left
          anchors.leftMargin: -leftPadding
          anchors.verticalCenter: parent.verticalCenter
          visible: network_question.welcome
          kind: "text"
          iconName: "chevron-left"
          mirrorInRtl: true
          text: qsTr( "Back" )
          onClicked: if( network_question.pickedIndex < 0 ) network_question.backRequested()
        }

        StepCounter
        {
          id: step_counter
          objectName: "networkStepCounter"
          anchors.horizontalCenter: parent.horizontalCenter
          anchors.verticalCenter: parent.verticalCenter
          visible: network_question.stepsDone.length > 1
          text: network_question.stepText
          current: network_question.stepIndex
          done: network_question.stepsDone
          oneColor: network_question.welcome
        }
      }

      // The hero: the hexagon on a faint comb, the name, the range.
      ColumnLayout
      {
        Layout.fillWidth: true
        visible: network_question.networkName.length > 0
        spacing: 6

        Item
        {
          id: comb
          objectName: "networkHexagon"
          Layout.alignment: Qt.AlignHCenter
          Layout.preferredWidth: large ? 92 : 61 // the drawing's own proportions
          Layout.preferredHeight: large ? largeHeight : smallHeight
          Accessible.ignored: true

          /** Large unless the page would not fit with it (fitTheHexagon()). */
          property bool large: true
          readonly property int largeHeight: 78
          readonly property int smallHeight: 52

          readonly property real unit: width / 132 // the prototype's drawing, 132 x 112, scaled

          Repeater
          {
            model: [ Qt.point( 22, 30 ), Qt.point( 110, 30 ), Qt.point( 16, 82 ), Qt.point( 116, 82 ), Qt.point( 66, 8 ) ]

            Hexagon
            {
              required property point modelData
              width: 14 * Math.sqrt( 3 ) * comb.unit + borderWidth
              height: 28 * comb.unit + borderWidth
              x: modelData.x * comb.unit - width / 2
              y: modelData.y * comb.unit - height / 2
              borderColor: Qt.alpha( NetworkColors.base( theme, network_question.colorIndex ), 0.3 )
              borderWidth: 1.5 * comb.unit
            }
          }

          Hexagon
          {
            width: 44 * Math.sqrt( 3 ) * comb.unit + borderWidth
            height: 88 * comb.unit + borderWidth
            x: 66 * comb.unit - width / 2
            y: 58 * comb.unit - height / 2
            color: NetworkColors.soft( theme, network_question.colorIndex )
            borderColor: NetworkColors.base( theme, network_question.colorIndex )
            borderWidth: 3 * comb.unit

            Icon
            {
              anchors.centerIn: parent
              name: network_question.networkKind === "wifi" ? "wifi" : network_question.networkKind === "cable" ? "cable" : "globe"
              size: comb.large ? 25 : 18
              color: NetworkColors.ink( theme, network_question.colorIndex )
            }
          }

          ParallelAnimation
          {
            id: pop_animation
            NumberAnimation { target: comb; property: "scale"; from: 0.7; to: 1; duration: 450; easing.type: Easing.OutBack; easing.overshoot: 2.2 }
            NumberAnimation { target: comb; property: "rotation"; from: -12; to: 0; duration: 450; easing.type: Easing.OutBack }
            NumberAnimation { target: comb; property: "opacity"; from: 0.2; to: 1; duration: 300 }
          }
        }

        PlainLabel
        {
          objectName: "networkName"
          Layout.fillWidth: true
          text: network_question.networkName
          font.pointSize: theme.fontSizeBody + 5
          font.weight: Font.ExtraBold
          color: theme.textPrimaryColor
          horizontalAlignment: Text.AlignHCenter
          wrapMode: Text.WordWrap
          Accessible.role: Accessible.Heading
          Accessible.name: text
        }

        Rectangle
        {
          Layout.alignment: Qt.AlignHCenter
          visible: network_question.networkRange.length > 0
          implicitWidth: range_label.implicitWidth + 16
          implicitHeight: range_label.implicitHeight + 4
          radius: 6
          color: NetworkColors.neutral( theme )

          PlainLabel
          {
            id: range_label
            anchors.centerIn: parent
            text: network_question.networkRange
            font.family: themeController.fixedFontFamily
            font.pointSize: theme.fontSizeCaption
            color: theme.textSecondaryColor
          }
        }
      }

      ColumnLayout
      {
        Layout.fillWidth: true
        spacing: 8

        Label
        {
          objectName: "networkQuestionTitle"
          textFormat: Text.PlainText
          Layout.fillWidth: true
          text: qsTr( "Where are you using BeeBEEP?" )
          font.bold: true
          font.pointSize: theme.fontSizeBody + 2
          color: theme.textPrimaryColor
          horizontalAlignment: Text.AlignHCenter
          wrapMode: Text.WordWrap
        }

        Label
        {
          textFormat: Text.PlainText
          Layout.fillWidth: true
          text: qsTr( "BeeBEEP found a new network: help it decide how to treat the people it meets here." )
          font.pointSize: theme.fontSizeCaption
          color: theme.textSecondaryColor
          horizontalAlignment: Text.AlignHCenter
          wrapMode: Text.WordWrap
        }
      }

      // The two places, the trusted one first; no word public or private on this page.
      Rectangle
      {
        objectName: "networkPlaces"
        Layout.fillWidth: true
        implicitHeight: places_column.implicitHeight + 2
        radius: 16
        color: theme.surfaceColor
        border.width: 1
        border.color: theme.dividerColor

        ColumnLayout
        {
          id: places_column
          anchors.fill: parent
          anchors.margins: 1
          spacing: 0

          NetworkPlaceRow
          {
            objectName: "networkAnswerTrustedPlace"
            //: The network question's first place: a network where the people met are trusted (private).
            title: qsTr( "Somewhere you trust" )
            //: Examples under "Somewhere you trust".
            examples: qsTr( "Home, the office, a friend's place" )
            iconName: "home"
            tileColor: theme.accentSoftColor
            iconColor: theme.accentColor
            picked: network_question.pickedIndex === 0
            onClicked: network_question.pick( 0 )
          }

          NetworkPlaceRow
          {
            objectName: "networkAnswerPublicPlace"
            title: qsTr( "In a public place" )
            examples: qsTr( "A cafe, a hotel, an airport, a school" )
            iconName: "coffee"
            tileColor: NetworkColors.neutral( theme )
            iconColor: theme.textSecondaryColor
            showDivider: false
            picked: network_question.pickedIndex === 1
            onClicked: network_question.pick( 1 )
          }
        }
      }
    }
  }

  // The small way out, pinned at the bottom: Later, and what an unanswered
  // network means under it. After the page in the tree, so Tab
  // reaches them last, as they are seen.
  ColumnLayout
  {
    id: ways_bar
    objectName: "networkQuestionWaysBar"
    width: page_column.width
    x: ( network_question.width - width ) / 2
    anchors.bottom: parent.bottom
    anchors.bottomMargin: 10
    spacing: 0

    Flow
    {
      id: ways_flow
      Layout.alignment: Qt.AlignHCenter
      Layout.maximumWidth: ways_bar.width
      spacing: 0

      ActionButton
      {
        objectName: "networkAnswerLater"
        kind: "text"
        text: qsTr( "Later" )
        Accessible.description: unknown_caption.text
        onClicked: if( network_question.pickedIndex < 0 ) network_question.putOff()
      }
    }

    Label
    {
      id: unknown_caption
      textFormat: Text.PlainText
      Layout.fillWidth: true
      text: qsTr( "Not sure? It counts as public: change it in Settings." )
      font.pointSize: theme.fontSizeSmall
      color: theme.textSecondaryColor
      horizontalAlignment: Text.AlignHCenter
      wrapMode: Text.WordWrap
    }

    PlainLabel
    {
      objectName: "networkQuestionNote"
      visible: text.length > 0
      Layout.fillWidth: true
      Layout.topMargin: 8
      text: network_question.note
      font.pointSize: theme.fontSizeSmall
      color: theme.textPrimaryColor
      horizontalAlignment: Text.AlignHCenter
      wrapMode: Text.WordWrap
      Accessible.role: Accessible.StaticText
      Accessible.name: text
    }
  }
}
