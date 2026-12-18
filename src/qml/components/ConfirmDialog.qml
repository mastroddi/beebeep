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

// The one confirmation of BeeBEEP: a title, the body declared inside, then
// its verbs as full-width buttons stacked in their order, Cancel always last
// (the shape of the delete dialogs of WhatsApp and iOS).
//
// **Deliberately the verb on the button, never Yes/No**: a button names what
// a tap does ("Delete", "Leave group"), so it reads without the question and
// a screen reader names it on its own. **Deliberately stacked, never side by
// side**: two or three verbs do not fit one row of a phone, and one row on the
// desktop and three on the phone would be two shapes to learn.
// **Deliberately its own buttons, never standardButtons**: Dialog.Yes and
// the like take their words from Qt's own qtbase translations, which
// BeeBEEP does not ship, so they stayed English in the Italian UI; qsTr()
// words come from BeeBEEP's own .ts files.
//
// A destructive verb (it loses data or people) is outlined in the danger
// colour and Cancel has the focus once the dialog opens, so Enter never
// destroys. Otherwise the first verb is the filled one and has the focus.
// A verb closes the dialog, then its onTriggered runs; Cancel, Escape and a
// tap outside reject it (onRejected). Enter presses the button in focus.
//
// **Never taller than the window**: in a short one the body scrolls between
// the title and the buttons, which stay in sight.
CardDialog
{
  id: confirm_dialog

  /** What the dialog is: a question (Plain), or a notice that informs (Info) or warns (Warning). */
  enum Kind { Plain, Info, Warning }

  /**
   * The kind's icon, centred above a centred title (Material's dialog with an icon); none for Plain, the default.
   * **Deliberately decorative**: the title says what the notice is, so a screen reader is told nothing twice.
   */
  property int kind: ConfirmDialog.Plain

  /**
   * The body, as declared inside: held by a Column, never the dialog's only child. **Deliberately**: with a wrapped
   * Label as its only child the dialog reads that Label's implicit height while working out its own, and in a window
   * made narrow -- the dialog's width, a share of its screen's, passing through 0 for the moment the screen takes to
   * leave the column beside the list -- the Label laid its text out again inside that read: a binding loop on
   * implicitHeight, in every style. A Column's height follows its children once they are laid out.
   */
  default property alias content: content_column.data
  /** The verbs, top to bottom, above Cancel. */
  property list<ConfirmAction> actions
  /** The last button's word: "Cancel", or one that says it better ("Continue" beside "Cancel transfer", "Stay"). */
  property string cancelText: qsTr( "Cancel" )
  /** What a screen reader says for the last button. */
  property string cancelAccessibleName: cancelText
  /** True when any verb shown destroys something: Cancel takes the focus. */
  readonly property bool destructive:
  {
    for( let i = 0; i < actions.length; ++i )
    {
      if( actions[ i ].visible && actions[ i ].destructive )
        return true
    }
    return false
  }
  /** The first verb shown that destroys nothing: the filled one, -1 when none. */
  readonly property int filledIndex:
  {
    for( let i = 0; i < actions.length; ++i )
    {
      if( actions[ i ].visible && !actions[ i ].destructive )
        return i
    }
    return -1
  }

  onOpened:
  {
    if( destructive || filledIndex < 0 )
      cancel_button.forceActiveFocus()
    else
      verb_repeater.itemAt( filledIndex ).forceActiveFocus()
  }

  // **Our own margin inside the card, the same on every style**: a style's is meant for its own frame
  // -- Fusion's 6 put the words against our rounded edge, iOS's is 16 and 23 -- so the title, the body and the buttons
  // sit 16 from the card's sides, the buttons 16 from its bottom. The title is the style's own Label (a header of our
  // own made Fusion report a binding loop): its margins are set once it exists, never as a grouped binding.
  padding: 16
  topPadding: 8
  contentHeight: content_column.implicitHeight // said: the scroll bar beside the body makes two of the dialog's children
  height: Math.min( implicitHeight, Overlay.overlay ? Overlay.overlay.height - 32 : implicitHeight )
  Component.onCompleted:
  {
    if( !header )
      return
    header.leftPadding = 16
    header.rightPadding = 16
    header.topPadding = Qt.binding( () => confirm_dialog.kind === ConfirmDialog.Plain ? 16 : 16 + kind_icon.size + 12 )
    header.bottomPadding = 0
    const style_alignment = header.horizontalAlignment
    header.horizontalAlignment = Qt.binding( () => confirm_dialog.kind === ConfirmDialog.Plain ? style_alignment : Text.AlignHCenter )
  }

  // Drawn inside the style's own title Label, in the room its top padding leaves: the title keeps its place in the card.
  Icon
  {
    id: kind_icon
    objectName: "confirmDialogKindIcon"
    parent: confirm_dialog.header
    visible: confirm_dialog.kind !== ConfirmDialog.Plain && parent !== null
    x: parent ? ( parent.width - width ) / 2 : 0
    y: 16
    size: 32
    // Empty for Plain: nothing loaded that is never shown.
    name: confirm_dialog.kind === ConfirmDialog.Warning ? "alert" : confirm_dialog.kind === ConfirmDialog.Info ? "info" : ""
    // Warning's words colour: the fill's light value is under 3:1 on the white card.
    color: confirm_dialog.kind === ConfirmDialog.Warning ? theme.warningTextColor : theme.accentColor
    Accessible.ignored: true
  }

  Flickable
  {
    id: content_flickable
    objectName: "confirmDialogBody"
    anchors.fill: parent
    implicitHeight: content_column.implicitHeight
    contentWidth: width
    contentHeight: content_column.implicitHeight
    boundsBehavior: Flickable.StopAtBounds
    interactive: contentHeight > height + 1 // a fraction of a pixel is the style's rounding, nothing to scroll
    clip: interactive
    ScrollBar.vertical: content_scroll_bar

    Column
    {
      id: content_column
      width: confirm_dialog.availableWidth
      spacing: 8
    }
  }

  // In the card's margin, never over the words.
  PageScrollBar
  {
    id: content_scroll_bar
    objectName: "confirmDialogScrollBar"
    flickable: content_flickable
    parent: content_flickable.parent
    x: content_flickable.width + 2
    height: content_flickable.height
    visible: content_flickable.interactive
    Accessible.ignored: true
  }

  footer: Control
  {
    leftPadding: 16
    rightPadding: 16
    topPadding: 0
    bottomPadding: 16
    background: null

    contentItem: ColumnLayout
    {
      spacing: 8

      Repeater
      {
        id: verb_repeater
        model: confirm_dialog.actions

        ActionButton
        {
          id: verb_button

          required property var modelData
          required property int index

          objectName: "confirmDialogAction" + verb_button.index
          wide: true
          Layout.fillWidth: true
          visible: verb_button.modelData.visible
          enabled: verb_button.modelData.enabled
          kind: verb_button.modelData.destructive ? "danger" : verb_button.index === confirm_dialog.filledIndex ? "filled" : "outlined"
          iconName: verb_button.modelData.icon.name
          text: verb_button.modelData.text
          Accessible.name: verb_button.modelData.accessibleName
          Keys.onReturnPressed: verb_button.click()
          Keys.onEnterPressed: verb_button.click()
          onClicked:
          {
            const verb = verb_button.modelData
            confirm_dialog.close()
            verb.trigger()
          }
        }
      }

      ActionButton
      {
        id: cancel_button
        objectName: "confirmDialogCancel"
        wide: true
        Layout.fillWidth: true
        text: confirm_dialog.cancelText
        Accessible.name: confirm_dialog.cancelAccessibleName
        Keys.onReturnPressed: cancel_button.click()
        Keys.onEnterPressed: cancel_button.click()
        onClicked: confirm_dialog.reject()
      }
    }
  }
}
