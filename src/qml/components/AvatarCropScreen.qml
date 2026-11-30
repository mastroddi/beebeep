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

// The avatar's crop, between choosing a picture and setting it -- your own
// and a group's alike (AvatarPhotoChooser.qml opens it): the picture under
// a round frame, the outside dimmed, as WhatsApp and Telegram show it.
// Drag moves it, a pinch or the wheel zooms around the fingers or the
// pointer; on a keyboard the arrows move it and + and - zoom. It always
// covers the circle (avatarCropper's rules): nothing else can be chosen.
// Cancel (outlined) and Use (filled) at the bottom; Back on a phone and
// Escape on a computer are Cancel. Use makes the square the circle holds
// (avatarCropper.crop()) and gives its PNG bytes to croppedTo(), never a file; a cancel gives
// cancelled(). Every time it closes, one of the two.
//
// **A modal Popup over the whole window, not a page of a StackView**: it
// opens from the first run, Edit profile, Your profile and a group's
// details alike, none of which reaches a stack from where the picture is
// chosen; and Qt Quick holds every shortcut behind a modal popup, so the
// Shell's own Back cannot take the page under it away.
Popup
{
  id: avatar_crop_screen
  objectName: "avatarCropScreen"

  /** The picture to crop, a file URL; avatarCropper.begin() has taken it. */
  property url source

  /** Use: the cut's file, a path in the picker's folder. */
  signal croppedTo( var png_bytes )
  signal cancelled()

  property bool used: false

  parent: Overlay.overlay
  x: 0
  y: 0
  width: parent ? parent.width : 0
  height: parent ? parent.height : 0
  modal: true
  focus: true
  padding: 0
  // Each side too: FluentWinUI3's Popup sets the four itself, which padding alone does not override.
  leftPadding: padding
  rightPadding: padding
  topPadding: padding
  bottomPadding: padding
  closePolicy: Popup.CloseOnEscape // Escape, and Android's Back: Cancel

  function use()
  {
    const png_bytes = avatarCropper.crop()
    if( png_bytes.byteLength === 0 )
      return
    avatar_crop_screen.used = true
    avatar_crop_screen.croppedTo( png_bytes )
    avatar_crop_screen.close()
  }

  onOpened:
  {
    avatar_crop_screen.used = false
    crop_area.forceActiveFocus( Qt.OtherFocusReason )
  }
  onClosed:
  {
    avatarCropper.end()
    if( !avatar_crop_screen.used )
      avatar_crop_screen.cancelled()
  }

  background: Rectangle
  {
    color: theme.backgroundColor
  }

  contentItem: FocusScope
  {
    Accessible.role: Accessible.Dialog
    Accessible.name: title_label.text

    ColumnLayout
    {
      // The picture edge to edge, the words and the buttons inside the page's margins.
      readonly property real sideMargin: 16
      anchors.fill: parent
      anchors.topMargin: 12 + avatar_crop_screen.SafeArea.margins.top
      anchors.bottomMargin: 12 + avatar_crop_screen.SafeArea.margins.bottom
      spacing: 12

      Label
      {
        id: title_label
        textFormat: Text.PlainText
        Layout.fillWidth: true
        Layout.leftMargin: parent.sideMargin + avatar_crop_screen.SafeArea.margins.left
        Layout.rightMargin: parent.sideMargin + avatar_crop_screen.SafeArea.margins.right
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        text: qsTr( "Move and scale" )
        color: theme.textPrimaryColor
        font.pointSize: theme.fontSizeTitle
        font.weight: Font.DemiBold
      }

      // The picture under its circle: media chrome, black in both themes.
      Control
      {
        id: crop_area
        objectName: "avatarCropArea"
        Layout.fillWidth: true
        Layout.fillHeight: true
        focusPolicy: Qt.StrongFocus
        clip: true
        padding: 0

        /** The circle's diameter: the area's short side, a margin of the picture showing around it. */
        readonly property real side: Math.max( 0, Math.min( width, height ) - 32 )
        readonly property real frameLeft: ( width - side ) / 2
        readonly property real frameTop: ( height - side ) / 2

        onSideChanged: avatarCropper.frameSide = crop_area.side
        Component.onCompleted: avatarCropper.frameSide = crop_area.side

        /** point, in the area's pixels, as the cropper takes an anchor: from the circle's middle. */
        function fromMiddle( point )
        {
          return Qt.point( point.x - crop_area.width / 2, point.y - crop_area.height / 2 )
        }

        Accessible.role: Accessible.Slider
        Accessible.name: qsTr( "Zoom" )
        Accessible.description: qsTr( "Drag or use the arrow keys to move the photo; pinch, scroll or use plus and minus to zoom." )
        Accessible.focusable: true
        Accessible.onIncreaseAction: avatarCropper.zoomIn()
        Accessible.onDecreaseAction: avatarCropper.zoomOut()

        Keys.onPressed: ( event ) =>
        {
          const step = ( event.modifiers & Qt.ShiftModifier ) ? 40 : 10
          switch( event.key )
          {
          case Qt.Key_Left: avatarCropper.panBy( -step, 0 ); break
          case Qt.Key_Right: avatarCropper.panBy( step, 0 ); break
          case Qt.Key_Up: avatarCropper.panBy( 0, -step ); break
          case Qt.Key_Down: avatarCropper.panBy( 0, step ); break
          case Qt.Key_Plus:
          case Qt.Key_Equal: avatarCropper.zoomIn(); break
          case Qt.Key_Minus: avatarCropper.zoomOut(); break
          default: return
          }
          event.accepted = true
        }

        background: Rectangle
        {
          color: "#000000"
        }

        contentItem: Item
        {
          Image
          {
            x: crop_area.frameLeft + avatarCropper.imageX
            y: crop_area.frameTop + avatarCropper.imageY
            width: avatarCropper.imageWidth
            height: avatarCropper.imageHeight
            source: avatar_crop_screen.source
            autoTransform: true
            fillMode: Image.Stretch
            smooth: true
            mipmap: true
            sourceSize: Qt.size( 2048, 2048 ) // drawn on a screen: a huge photo decoded smaller, the cut reads it whole
            Accessible.ignored: true
          }

          // Outside the circle, dimmed: the area with the circle cut out (odd-even fill).
          Canvas
          {
            id: dim_canvas
            anchors.fill: parent
            Accessible.ignored: true
            onWidthChanged: dim_canvas.requestPaint()
            onHeightChanged: dim_canvas.requestPaint()
            onPaint:
            {
              const context = dim_canvas.getContext( "2d" )
              context.reset()
              context.fillStyle = Qt.alpha( "#000000", 0.6 )
              context.fillRule = Qt.OddEvenFill
              context.beginPath()
              context.rect( 0, 0, dim_canvas.width, dim_canvas.height )
              context.ellipse( crop_area.frameLeft, crop_area.frameTop, crop_area.side, crop_area.side )
              context.fill()
            }
          }

          // The circle's edge, thicker while the keyboard is on the picture.
          Rectangle
          {
            x: crop_area.frameLeft
            y: crop_area.frameTop
            width: crop_area.side
            height: crop_area.side
            radius: crop_area.side / 2
            color: "transparent"
            border.color: "#FFFFFF"
            border.width: crop_area.visualFocus ? 3 : 1
            Accessible.ignored: true
          }
        }

        // One finger, or the mouse: the picture follows.
        DragHandler
        {
          id: drag_handler
          target: null
          maximumPointCount: 1
          property vector2d last: Qt.vector2d( 0, 0 )
          onActiveChanged: drag_handler.last = Qt.vector2d( 0, 0 )
          onActiveTranslationChanged:
          {
            const delta = drag_handler.activeTranslation.minus( drag_handler.last )
            drag_handler.last = drag_handler.activeTranslation
            avatarCropper.panBy( delta.x, delta.y )
          }
        }

        // Two fingers, or a trackpad's pinch: zoomed around their middle, moved as they move.
        PinchHandler
        {
          target: null
          rotationAxis.enabled: false
          onScaleChanged: ( delta ) =>
          {
            const anchor = crop_area.fromMiddle( centroid.position )
            avatarCropper.zoomBy( delta, anchor.x, anchor.y )
          }
          onTranslationChanged: ( delta ) => avatarCropper.panBy( delta.x, delta.y )
        }

        WheelHandler
        {
          target: null
          acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
          onWheel: ( event ) =>
          {
            const anchor = crop_area.fromMiddle( point.position )
            avatarCropper.zoomBy( Math.pow( 1.0015, event.angleDelta.y ), anchor.x, anchor.y )
          }
        }
      }

      // Cancel and Use as every page's pair (PinnedActionBar.qml), on a computer too: the desktop keeps the phone's look. Use filled
      // and last, both as wide as the column allows up to a readable width; the screen keeps its own edges and insets.
      PinnedActionBar
      {
        Layout.fillWidth: true
        Layout.leftMargin: parent.sideMargin + avatar_crop_screen.SafeArea.margins.left
        Layout.rightMargin: parent.sideMargin + avatar_crop_screen.SafeArea.margins.right
        keepsClearOfEdges: false
        readableWidth: 480

        ActionButton
        {
          objectName: "avatarCropCancelButton"
          Layout.fillWidth: true
          wide: true
          text: qsTr( "Cancel" )
          onClicked: avatar_crop_screen.close()
        }

        ActionButton
        {
          objectName: "avatarCropUseButton"
          Layout.fillWidth: true
          wide: true
          kind: "filled"
          //: A button: the verb.
          text: qsTr( "Use" )
          enabled: avatarCropper.ready
          onClicked: avatar_crop_screen.use()
        }
      }
    }
  }
}
