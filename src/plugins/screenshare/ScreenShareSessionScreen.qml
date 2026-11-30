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
import QtMultimedia
import BeeBEEP

// The viewer's screen of a screen share: what BeeBEEP loads from
// PluginManifest::sessionScreenUrl into its generic session screen, handing
// it `session` -- the share's GUI part (ScreenShareGuiPart) -- and
// `sessionId`. The sharer's own side opens none (its bar is its screen).
//
// The share's state is the part's mirror (`share`: state, sharerName,
// width, paused); the picture is the part's, handed to a VideoOutput:
// texture upload and scaling are Qt's, no image reloaded per
// frame. **Fit** shows the whole screen in the window; **100 %** shows it
// pixel for pixel, scrolled with the wheel or a drag -- and on a touch
// screen pinched to any size in between. The pointer is drawn over it at
// the position the sharer sends, an arrow of BeeBEEP's own when the
// sharer's shape is unknown. The line on top says whose screen and how it
// stands: waiting for the first picture, since when, paused by the sharer
// (the last picture kept as it was, not dimmed: dimmed reads as broken),
// or ended.
Item
{
  id: screen_share_screen

  property var session: null
  property var sessionId: ""

  // Until BeeBEEP has made the part, `session` is the plain mirror: nothing of the part's is read from it.
  readonly property var share: screen_share_screen.session && screen_share_screen.session.mirror ? screen_share_screen.session.mirror : null
  readonly property int pictureWidth: screen_share_screen.share ? screen_share_screen.session.pictureWidth : 0
  readonly property int pictureHeight: screen_share_screen.share ? screen_share_screen.session.pictureHeight : 0
  property bool fit: true
  property real zoom: 1.0
  readonly property date since: new Date()
  /**
   * The shared screen's own size, read by BeeBEEP's session screen to open its window at these proportions (once):
   * the Offer's size, then the frames'; 0 x 0 until one is known.
   */
  readonly property size preferredContentSize: screen_share_screen.share && screen_share_screen.share.width > 0 && screen_share_screen.share.height > 0
    ? Qt.size( screen_share_screen.share.width, screen_share_screen.share.height ) : Qt.size( 0, 0 )
  /** What this screen shows besides the picture: the status line above it. */
  readonly property size contentChrome: Qt.size( 0, status_row.implicitHeight + status_row.Layout.topMargin + status_row.Layout.bottomMargin )

  // The VideoOutput's sink is the part's from the first picture on, and again if the part comes later.
  onShareChanged: if( screen_share_screen.share ) screen_share_screen.session.videoSink = video_output.videoSink
  Component.onCompleted: if( screen_share_screen.share ) screen_share_screen.session.videoSink = video_output.videoSink

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    RowLayout
    {
      id: status_row
      Layout.fillWidth: true
      Layout.margins: 8
      spacing: 8

      PlainLabel
      {
        id: status_label
        objectName: "screenShareStatus"
        Layout.fillWidth: true
        elide: Text.ElideRight
        color: theme.textPrimaryColor
        text:
        {
          if( !screen_share_screen.share )
            return ""
          const name = screen_share_screen.share.sharerName || qsTr( "Unknown" )
          if( screen_share_screen.share.state === "ended" )
            return qsTr( "%1's screen, ended" ).arg( name )
          // Paused before the first picture too: the sharer said why nothing comes.
          if( screen_share_screen.share.state === "running" && screen_share_screen.share.paused )
            //: The sharer stopped the picture for a while; the share stays open. %1 whose screen.
            return qsTr( "%1's screen, paused" ).arg( name )
          if( screen_share_screen.share.state !== "running" || screen_share_screen.pictureWidth === 0 )
            return qsTr( "%1's screen, waiting for the picture" ).arg( name )
          // The system's short time, 12 hours where it says so, as every time of day BeeBEEP shows. Written here,
          // not through BeeBEEP's DateTimeFormat.js: a plugin's screen reaches only what the BeeBEEP module exports,
          // and a script of the app's own folder is not among it.
          //: %1 whose screen, %2 the time it began ("10:42").
          return qsTr( "%1's screen, since %2" ).arg( name ).arg( screen_share_screen.since.toLocaleTimeString( Qt.locale(), Locale.ShortFormat ) )
        }
      }

      ActionButton
      {
        id: fit_button
        objectName: "screenShareFitButton"
        checkable: true
        checked: !screen_share_screen.fit
        //: The viewer's toggle: the whole screen in the window, or its pixels one for one.
        text: screen_share_screen.fit ? qsTr( "100 %" ) : qsTr( "Fit" )
        Accessible.name: screen_share_screen.fit ? qsTr( "Show at 100 %" ) : qsTr( "Fit to the window" )
        onClicked:
        {
          screen_share_screen.fit = !screen_share_screen.fit
          screen_share_screen.zoom = 1.0
        }
      }
    }

    Flickable
    {
      id: flick
      Layout.fillWidth: true
      Layout.fillHeight: true
      clip: true
      interactive: !screen_share_screen.fit
      boundsBehavior: Flickable.StopAtBounds
      contentWidth: screen_share_screen.fit ? width : Math.max( width, screen_share_screen.pictureWidth * screen_share_screen.zoom )
      contentHeight: screen_share_screen.fit ? height : Math.max( height, screen_share_screen.pictureHeight * screen_share_screen.zoom )
      ScrollBar.vertical: ScrollBar { policy: flick.interactive ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }
      ScrollBar.horizontal: ScrollBar { policy: flick.interactive ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }

      Rectangle
      {
        width: flick.contentWidth
        height: flick.contentHeight
        color: "black"

        VideoOutput
        {
          id: video_output
          objectName: "screenShareVideo"
          anchors.fill: parent
          fillMode: VideoOutput.PreserveAspectFit
          Accessible.role: Accessible.Graphic
          Accessible.name: status_label.text
        }

        // The pointer, where the sharer's is: the picture's pixels mapped onto what the output shows.
        Canvas
        {
          id: pointer
          readonly property point at: screen_share_screen.share ? screen_share_screen.session.cursor : Qt.point( -1, -1 )
          readonly property rect shown: video_output.contentRect
          visible: at.x >= 0 && at.y >= 0 && screen_share_screen.pictureWidth > 0
          width: 14
          height: 21
          x: shown.x + at.x * shown.width / Math.max( 1, screen_share_screen.pictureWidth )
          y: shown.y + at.y * shown.height / Math.max( 1, screen_share_screen.pictureHeight )
          onPaint:
          {
            const context = getContext( "2d" )
            context.reset()
            context.beginPath()
            context.moveTo( 1, 1 )
            context.lineTo( 1, 18 )
            context.lineTo( 5, 14 )
            context.lineTo( 8, 20 )
            context.lineTo( 11, 19 )
            context.lineTo( 8, 13 )
            context.lineTo( 13, 13 )
            context.closePath()
            context.fillStyle = "black"
            context.strokeStyle = "white"
            context.lineWidth = 1.5
            context.fill()
            context.stroke()
          }
          Accessible.ignored: true
        }
      }

      // A pinch on a touch screen: from Fit to any size, scrolled where the fingers are.
      PinchHandler
      {
        property real startZoom: 1.0
        target: null
        onActiveChanged:
        {
          if( !active )
            return
          // From Fit, the size the picture is shown at now.
          startZoom = screen_share_screen.fit && screen_share_screen.pictureWidth > 0 ? video_output.contentRect.width / screen_share_screen.pictureWidth : screen_share_screen.zoom
          screen_share_screen.fit = false
        }
        onActiveScaleChanged: if( active ) screen_share_screen.zoom = Math.min( 4.0, Math.max( 0.1, startZoom * activeScale ) )
      }
    }
  }
}
