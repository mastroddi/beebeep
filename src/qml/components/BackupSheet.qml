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

// The sheet over the window while a backup runs: "Backing up...", the step
// ("Copying your data", then "Writing the file") and the percentage, with
// Cancel. **The end is said where the progress was**: where the file is,
// with Open folder (on a desktop) and Close; or why it failed, with Close.
// A cancel closes it with no word. Never closed by a tap outside or Escape
// while the export runs: Cancel is the one way, so the person always sees
// the end of what they started.
CardDialog
{
  id: backup_sheet
  objectName: "backupSheet"

  /** A phone or a tablet: no folder to open. */
  readonly property bool isMobile: Qt.platform.os === "android" || Qt.platform.os === "ios"

  // What the sheet shows, each bound to backupController, their only source. **Deliberately properties of the
  // sheet's own**: the console's "backup/sheet" sets them, for the screenshot of a backup half written that no
  // real export holds still long enough to take; every opening binds them to the controller again.
  property bool running: backupController.running
  property int step: backupController.step
  property int percent: backupController.percent
  property bool ended: backupController.ended
  property bool succeeded: backupController.succeeded
  property string endSentence: backupController.endSentence

  /** Every property above bound to backupController again, whatever was set on it before. */
  function followController()
  {
    running = Qt.binding( function() { return backupController.running } )
    step = Qt.binding( function() { return backupController.step } )
    percent = Qt.binding( function() { return backupController.percent } )
    ended = Qt.binding( function() { return backupController.ended } )
    succeeded = Qt.binding( function() { return backupController.succeeded } )
    endSentence = Qt.binding( function() { return backupController.endSentence } )
  }

  onAboutToShow: followController()

  modal: true
  closePolicy: backup_sheet.running ? Popup.NoAutoClose : ( Popup.CloseOnEscape | Popup.CloseOnPressOutside )
  anchors.centerIn: Overlay.overlay
  width: Math.min( parent ? parent.width * 0.9 : 360, 420 )
  // Saved: the heading says so; a failure keeps "Backing up...", its sentence saying what went wrong.
  heading: backup_sheet.ended && backup_sheet.succeeded ? qsTr( "Backup saved" ) : qsTr( "Backing up..." )

  // **A path breaks only after a folder**: a zero-width space after each separator, a word joiner after a colon or a
  // hyphen, in the text shown only -- "saved in C:" with "\Users\..." on the next line read as two things.
  function breakablePath( text )
  {
    return text.replace( /[\\/]/g, "$&\u200B" ).replace( /[:-]/g, "$&\u2060" )
  }
  padding: 16

  Connections
  {
    target: backupController
    function onCancelled() { backup_sheet.close() }
    function onStateChanged()
    {
      // The controller's own end, read here: the sheet's copies may not have followed the signal yet.
      if( backupController.ended && backupController.endSentence.length > 0 )
        end_text.Accessible.announce( backupController.endSentence, Accessible.Polite )
    }
  }

  ColumnLayout
  {
    width: backup_sheet.availableWidth
    spacing: 12

    // While it runs: the step, the bar, the percentage.
    PlainLabel
    {
      objectName: "backupStepText"
      Layout.fillWidth: true
      visible: !backup_sheet.ended
      wrapMode: Text.WordWrap
      text: backup_sheet.step === 0 ? qsTr( "Copying your data" ) : qsTr( "Writing the file" )
    }

    ProgressBar
    {
      objectName: "backupProgressBar"
      Layout.fillWidth: true
      visible: !backup_sheet.ended
      from: 0
      to: 100
      indeterminate: backup_sheet.percent < 0
      value: Math.max( 0, backup_sheet.percent )
      Accessible.name: step_percent.text.length > 0 ? step_percent.text : qsTr( "Backing up..." )
    }

    PlainLabel
    {
      id: step_percent
      objectName: "backupPercentText"
      visible: !backup_sheet.ended && backup_sheet.percent >= 0
      text: backup_sheet.percent >= 0 ? Qt.locale().toString( backup_sheet.percent ) + "%" : ""
    }

    // At the end, in the same place: where the file is, or why it failed.
    PlainLabel
    {
      id: end_text
      objectName: "backupEndText"
      Layout.fillWidth: true
      visible: backup_sheet.ended
      wrapMode: Text.Wrap
      text: backup_sheet.breakablePath( backup_sheet.endSentence )
      Accessible.name: backup_sheet.endSentence
    }

    Flow
    {
      Layout.fillWidth: true
      spacing: 8

      ActionButton
      {
        objectName: "backupCancelButton"
        visible: backup_sheet.running
        text: qsTr( "Cancel" )
        onClicked: backupController.cancel()
      }

      ActionButton
      {
        objectName: "backupOpenFolderButton"
        visible: backup_sheet.ended && backup_sheet.succeeded && !backup_sheet.isMobile
        text: qsTr( "Open folder" )
        onClicked: backupController.revealFile() // the folder, the file just written selected in it
      }

      ActionButton
      {
        objectName: "backupCloseButton"
        visible: backup_sheet.ended
        text: qsTr( "Close" )
        onClicked: backup_sheet.close()
      }
    }
  }
}
