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
import "../components/DateTimeFormat.js" as DateTimeFormat

// The wrong-clock banner's page: what the device's clock says against
// what BeeBEEP knows, and the two answers. Below the build date the clock
// is wrong for certain: only "Use this time". Below what BeeBEEP last
// stored it may be behind now or have been ahead then: "The clock is
// right" too. **Never the system clock**: what is set here is BeeBEEP's own
// time, until the device's clock is corrected or the next start finds it
// right. Ignored, nothing stops working -- BeeBEEP keeps counting from what
// it knows. The page closes once the clock no longer looks wrong.
Item
{
  id: clock_screen
  objectName: "clockScreen" // Shell.showClock() finds it on top

  readonly property bool certain: appController.clockFloor === "Build"
  /** "Set the time"'s choice, local: where the wheels start, BeeBEEP's own now. */
  property string chosenDate
  property int chosenHour: 0
  property int chosenMinute: 0
  property bool refused: false
  /** The date and time wheels opened, as a tap on the row opens them -- the console's gui_show, for the screenshots. */
  property bool dateTimeAsked: false
  onDateTimeAskedChanged: if( dateTimeAsked ) date_time_picker.open()

  Component.onCompleted:
  {
    const now = appController.clockNow()
    clock_screen.chosenDate = now.date
    clock_screen.chosenHour = now.hour
    clock_screen.chosenMinute = now.minute
  }

  Connections
  {
    target: appController
    function onClockStateChanged()
    {
      if( !appController.clockLooksWrong )
        clock_screen.StackView.view.back()
    }
    // "Use this time" answered: refused, the line under the wheels says why.
    function onClockTimeAnswered( accepted )
    {
      clock_screen.refused = !accepted
    }
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      objectName: "clockHeader"
      Layout.fillWidth: true
      title: qsTr( "Your device's clock" )
      onBackRequested: clock_screen.StackView.view.back()
    }

    Flickable
    {
      id: flickable
      objectName: "clockFlickable"
      Layout.fillWidth: true
      Layout.fillHeight: true
      contentWidth: width
      contentHeight: content_column.implicitHeight + 32
      clip: true
      ScrollBar.vertical: PageScrollBar { flickable: flickable }

      ColumnLayout
      {
        id: content_column
        // At most its stack's readable width, centred: cards do not stretch across a wide window.
        width: Math.min( parent.width - 32, clock_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 16
        spacing: 16

        PlainLabel
        {
          objectName: "clockExplanation"
          Layout.fillWidth: true
          wrapMode: Text.WordWrap
          color: theme.textPrimaryColor
          text: clock_screen.certain
            //: %1 is the time the device's clock shows, %2 a date, %3 the name of the app.
            ? qsTr( "Your device's clock says %1, before this %3 was made (%2): it is wrong." )
                .arg( appController.clockSystemDateText ).arg( appController.clockFloorDateText ).arg( Qt.application.name )
            //: %1 is the time the device's clock shows, %2 a date, %3 the name of the app.
            : qsTr( "Your device's clock says %1, but %3 last ran on %2: either the clock is behind now, or it was ahead then." )
                .arg( appController.clockSystemDateText ).arg( appController.clockFloorDateText ).arg( Qt.application.name )
        }

        PlainLabel
        {
          Layout.fillWidth: true
          wrapMode: Text.WordWrap
          color: theme.textSecondaryColor
          text: qsTr( "%1 keeps its own time from what it knows, so your messages stay in order. Set the right time here, or correct your device's clock: %1 never changes it." ).arg( Qt.application.name )
        }

        SettingsSection
        {
          Layout.fillWidth: true
          title: qsTr( "Set the time" )

          SettingsRow
          {
            objectName: "clockDateTimeRow"
            iconName: "clock"
            title: qsTr( "Date and time" )
            // Under the title, never beside it: a date in full does not fit a phone's row with it.
            subtitle: appController.birthDateText( clock_screen.chosenDate ) + ", " + DateTimeFormat.timeOfDay( new Date( 2000, 0, 1, clock_screen.chosenHour, clock_screen.chosenMinute ) )
            navigates: true
            showDivider: false
            onClicked: date_time_picker.open()
          }
        }

        PlainLabel
        {
          objectName: "clockRefusedLine"
          Layout.fillWidth: true
          visible: clock_screen.refused
          wrapMode: Text.WordWrap
          color: theme.dangerColor
          //: %1 is the name of the app.
          text: qsTr( "That is before this %1 was made: choose a later time." ).arg( Qt.application.name )
          onVisibleChanged: if( visible ) Accessible.announce( text, Accessible.Assertive )
        }

        PlainLabel
        {
          Layout.fillWidth: true
          visible: !clock_screen.certain
          wrapMode: Text.WordWrap
          color: theme.textSecondaryColor
          text: qsTr( "If your device's clock is right now, what %1 stored was written while it was ahead: %1 takes your device's time and stops asking." ).arg( Qt.application.name )
        }
      }
    }

    // The page's two ways on, pinned under the explanation: the device's clock (when it may be right) beside the time chosen.
    PinnedActionBar
    {
      Layout.fillWidth: true
      readableWidth: content_column.width

      ActionButton
      {
        objectName: "clockIsRightButton"
        wide: true
        Layout.fillWidth: true
        visible: !clock_screen.certain
        text: qsTr( "The clock is right" )
        onClicked: appController.confirmSystemClock()
      }

      ActionButton
      {
        objectName: "useThisTimeButton"
        wide: true
        kind: "filled"
        Layout.fillWidth: true
        text: qsTr( "Use this time" )
        onClicked: appController.setClockTime( clock_screen.chosenDate, clock_screen.chosenHour, clock_screen.chosenMinute )
      }
    }
  }

  DatePicker
  {
    id: date_time_picker
    title: qsTr( "Date and time" )
    locale: appController.languageLocale
    withTime: true
    clearable: false
    earliestDate: appController.clockEarliestDate
    date: clock_screen.chosenDate
    hour: clock_screen.chosenHour
    minute: clock_screen.chosenMinute
    onEdited:
    {
      clock_screen.chosenDate = date_time_picker.date
      clock_screen.chosenHour = date_time_picker.hour
      clock_screen.chosenMinute = date_time_picker.minute
      clock_screen.refused = false
    }
  }
}
