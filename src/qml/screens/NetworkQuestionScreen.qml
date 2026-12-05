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
import "../components"

// The network question as a page over everything (Shell.qml, while
// networkController.askedNetworkId is set): a network joined later, asked
// the next time the window comes to the front -- never in the middle of a
// message, never a bar. One page per network, counted ("Network 2 of 3"):
// an answer slides the page to the next network, the new one's hexagon
// coming in with a small snap; after the last the page closes and the
// snackbar says how many were set (Shell.qml). "Later" and Back put the
// rest of the round off for this run.
//
// **Deliberately deaf to the click that brought it**: on macOS the click
// that brings an inactive window forward reaches the control under it too,
// and the page may appear at that very activation. Its back arrow sits
// where a chat's own does: one click meant to bring BeeBEEP forward put the
// question off unseen. The page takes no pointer input until it has been
// on screen armingMsecs in an active window; the keyboard and a screen
// reader's actions are never held back.
//
// **Two pages for the slide**: the one shown is bound to the controller;
// the one leaving is a still copy of what was shown, taken as the network
// asked changes, sliding out as the new one slides in. With the system's
// reduced motion, a cross-fade only.
Item
{
  id: network_question_screen

  /** How long the page must have been on screen in an active window before a click answers it. */
  readonly property int armingMsecs: 400
  /** True once armingMsecs have passed since the page came on screen in an active window; false again whenever the window goes inactive. */
  property bool armed: false
  readonly property bool inFront: network_question_screen.visible && Window.active

  onInFrontChanged: network_question_screen.arm()

  function arm()
  {
    network_question_screen.armed = false
    if( network_question_screen.inFront )
      arming_timer.restart()
    else
      arming_timer.stop()
  }

  Timer
  {
    id: arming_timer
    interval: network_question_screen.armingMsecs
    onTriggered: network_question_screen.armed = true
  }

  /** What the page showed last: the leaving page's copy at the next change. */
  property var shown: ( {} )

  /** What the bound page shows now, read from the controller itself: the page's own bindings may not have followed yet. */
  function capture()
  {
    return {
      networkId: networkController.askedNetworkId,
      stepText: network_question_screen.stepText(),
      stepIndex: networkController.askedIndex,
      stepsDone: networkController.askedDone,
      colorIndex: Math.max( 0, networkController.askedIndex ),
      networkKind: networkController.askedNetworkKind,
      networkName: networkController.askedNetworkName,
      networkRange: networkController.askedNetworkRange
    }
  }

  function stepText()
  {
    return qsTr( "Network %1 of %2" ).arg( networkController.askedIndex + 1 ).arg( networkController.askedCount )
  }

  function slideToTheNext()
  {
    for( const key of Object.keys( network_question_screen.shown ) )
      if( key !== "networkId" )
        leaving_page[ key ] = network_question_screen.shown[ key ]
    leaving_page.pickedIndex = current_page.pickedIndex
    leaving_page.visible = true
    current_page.reset()
    slide_animation.restart()
    current_page.pop()
  }

  Component.onCompleted:
  {
    network_question_screen.shown = network_question_screen.capture()
    current_page.pop()
    network_question_screen.arm()
  }

  Connections
  {
    target: networkController
    function onAskedNetworkChanged()
    {
      const previous_id = network_question_screen.shown.networkId || ""
      const asked_id = networkController.askedNetworkId
      if( asked_id.length > 0 && previous_id.length > 0 && asked_id !== previous_id )
        network_question_screen.slideToTheNext()
      network_question_screen.shown = network_question_screen.capture()
    }
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "New network" )
      onBackRequested: networkController.putOffAsked()
    }

    Item
    {
      id: pages
      Layout.fillWidth: true
      Layout.fillHeight: true
      clip: true

      NetworkQuestion
      {
        id: leaving_page
        objectName: "networkQuestionLeaving"
        width: pages.width
        height: pages.height
        visible: false
        enabled: false
        Accessible.ignored: true
      }

      NetworkQuestion
      {
        id: current_page
        objectName: "networkQuestion"
        width: pages.width
        height: pages.height
        stepText: network_question_screen.stepText()
        stepIndex: networkController.askedIndex
        stepsDone: networkController.askedDone
        colorIndex: Math.max( 0, networkController.askedIndex )
        networkKind: networkController.askedNetworkKind
        networkName: networkController.askedNetworkName
        networkRange: networkController.askedNetworkRange
        onAnswered: function( category ) { networkController.answerAsked( category ) }
        onPutOff: networkController.putOffAsked()
      }

      ParallelAnimation
      {
        id: slide_animation
        readonly property real distance: theme.reducedMotion ? 0 : pages.width * 0.6
        readonly property int duration: theme.reducedMotion ? 200 : 380

        NumberAnimation { target: leaving_page; property: "x"; from: 0; to: -slide_animation.distance; duration: slide_animation.duration; easing.type: Easing.OutCubic }
        NumberAnimation { target: leaving_page; property: "opacity"; from: 1; to: 0; duration: slide_animation.duration; easing.type: Easing.OutCubic }
        NumberAnimation { target: current_page; property: "x"; from: slide_animation.distance; to: 0; duration: slide_animation.duration; easing.type: Easing.OutCubic }
        NumberAnimation { target: current_page; property: "opacity"; from: 0; to: 1; duration: slide_animation.duration; easing.type: Easing.OutCubic }

        onFinished: leaving_page.visible = false
      }
    }
  }

  // Over everything, pointer only: no role, no name, no focus, so the Tab
  // order and a screen reader's activation stay the page's own.
  MouseArea
  {
    id: first_click_catcher
    objectName: "networkQuestionFirstClickCatcher"
    anchors.fill: parent
    z: 1
    enabled: !network_question_screen.armed
    acceptedButtons: Qt.AllButtons
    activeFocusOnTab: false
    Accessible.ignored: true
  }
}
