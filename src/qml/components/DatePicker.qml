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

// A date chosen on three wheels -- day, month (by its name) and year, in
// the locale's order -- with OK ("Done" below: the button that
// confirms), Cancel and Clear: a panel from the bottom on one column, a
// popup in the middle on two (FormFactor's rule, the one Shell.qml's
// isWide reads: a phone always gets the panel). Nothing in it is about a
// birth date: the caller gives the bounds (DateFieldRow.qml, the profile
// screen's birth date).
//
// **What cannot be chosen is not shown**: the day wheel has the days the
// shown month of the shown year has, the months and the days stop at
// earliestDate and latestDate, and turning the month or the year moves a
// day that no longer exists to the last one that does -- and the next
// month that has it shows the chosen day again, so a flick through
// February does not lose a 31. No date the wheels show can be refused, so
// there is no message to show under them. The wheels do not wrap: at a
// bound they stop.
//
// **The wheels are a view of shownYear/shownMonth/shownDay, set only by
// show()**: a Tumbler resets its currentIndex when its model changes and
// moves it while its size settles, so the models and the indexes are
// written together by syncWheels() under a guard, only a drag or a flick
// is the user's, and any other move is put back.
//
// **`date` changes only on Done or Clear** (then edited() is emitted):
// the wheels are a draft, and Cancel, Escape or a tap outside leave it as
// it was. Opened on no date the wheels show startDate, which is not a date
// chosen until Done; opened on a date outside the bounds (an import's
// 1850) they show the nearer bound, and `date` stays until Done.
//
// **The value is ISO text** ("" or "yyyy-MM-dd"), never a JS Date: a Date
// carries a time and a time zone, and a midnight shifted by one hour is
// the previous day. The names leave room for a month grid beside the
// wheels one day (a date near today): nothing here says "wheel" but the
// wheels themselves.
//
// **A moment, with withTime**: two more wheels under the date's, hours
// and minutes (24 hours, as BeeBEEP writes every time), chosen with it and
// written with it by Done (`hour`, `minute`) -- one control for "Set the
// time" rather than a second picker beside this one. A moment has no
// "none": `clearable` false hides Clear.
Popup
{
  id: date_picker

  /** The chosen date, "yyyy-MM-dd", or "" for none -- written only by Done and Clear. */
  property string date
  /** The first day that can be chosen, "yyyy-MM-dd". */
  property string earliestDate: "1900-01-01"
  /** The last day that can be chosen, "yyyy-MM-dd". */
  property string latestDate: "2100-12-31"
  /** What the wheels show when opened on no date, "yyyy-MM-dd"; "" for latestDate. */
  property string startDate
  /** Shown above the wheels; "" for none. */
  property string title
  /** Hours and minutes wheels under the date's: a moment, not only a day. */
  property bool withTime: false
  /** The chosen hour (0-23) and minute -- written only by Done, with `date`, while withTime. */
  property int hour: 0
  property int minute: 0
  /** False hides Clear, for a value that cannot be "none" (a moment). */
  property bool clearable: true

  /** "day", "month", "year" in the order the short date format of the Popup's own locale writes them (the month names come from it too). */
  readonly property var fieldOrder:
  {
    const format = date_picker.locale.dateFormat( Locale.ShortFormat )
    const fields = [ { key: "day", at: format.indexOf( "d" ) },
                     { key: "month", at: format.indexOf( "M" ) },
                     { key: "year", at: format.indexOf( "y" ) } ]
    if( fields.some( field => field.at < 0 ) )
      return [ "day", "month", "year" ]
    fields.sort( ( a, b ) => a.at - b.at )
    return fields.map( field => field.key )
  }

  /** A panel from the bottom (one column) or a popup in the middle (two) -- Shell.qml's isWide, FormFactor's rule: always the panel on a phone. */
  readonly property bool wide: Overlay.overlay ? !formFactor.isPhone && Overlay.overlay.width >= formFactor.wideBreakpoint : false

  /** The date the wheels show, "yyyy-MM-dd" -- what Done would choose. */
  readonly property string shownDate: date_picker.isoText( date_picker.shownYear, date_picker.shownMonth, date_picker.shownDay )

  property int shownYear: 2000
  property int shownMonth: 1
  property int shownDay: 1
  property int shownHour: 0
  property int shownMinute: 0
  /** The month and the day last chosen on their own wheels: a short month shows its last day, the next long one this day again. */
  property int wantedMonth: 1
  property int wantedDay: 1

  /** Emitted after Done or Clear wrote `date` -- never after Cancel. */
  signal edited()

  property var wheels: ({})
  property bool syncing: false
  property string typedText
  property string typedField

  function twoDigits( value )
  {
    return value < 10 ? "0" + value : "" + value
  }

  function isoText( year, month, day )
  {
    return ( "000" + year ).slice( -4 ) + "-" + twoDigits( month ) + "-" + twoDigits( day )
  }

  function daysInMonth( year, month )
  {
    if( month === 2 )
      return ( year % 4 === 0 && year % 100 !== 0 ) || year % 400 === 0 ? 29 : 28
    return [ 4, 6, 9, 11 ].indexOf( month ) >= 0 ? 30 : 31
  }

  /** { year, month, day } for a real day written "yyyy-MM-dd", else null. */
  function parse( iso_text )
  {
    const parts = /^([0-9]{4})-([0-9]{2})-([0-9]{2})$/.exec( iso_text || "" )
    if( !parts )
      return null
    const year = parseInt( parts[ 1 ], 10 )
    const month = parseInt( parts[ 2 ], 10 )
    const day = parseInt( parts[ 3 ], 10 )
    if( month < 1 || month > 12 || day < 1 || day > date_picker.daysInMonth( year, month ) )
      return null
    return { year: year, month: month, day: day }
  }

  function dayNumber( parts )
  {
    return parts.year * 10000 + parts.month * 100 + parts.day
  }

  readonly property var earliest: date_picker.parse( date_picker.earliestDate ) || { year: 1900, month: 1, day: 1 }
  readonly property var latest:
  {
    const parts = date_picker.parse( date_picker.latestDate )
    return parts && date_picker.dayNumber( parts ) >= date_picker.dayNumber( date_picker.earliest ) ? parts : date_picker.earliest
  }

  /** The first and the last value field's wheel can show while the other two show what they show. */
  function firstValue( field )
  {
    if( field === "hour" || field === "minute" )
      return 0
    if( field === "year" )
      return date_picker.earliest.year
    if( field === "month" )
      return date_picker.shownYear === date_picker.earliest.year ? date_picker.earliest.month : 1
    return date_picker.shownYear === date_picker.earliest.year && date_picker.shownMonth === date_picker.earliest.month ? date_picker.earliest.day : 1
  }

  function lastValue( field )
  {
    if( field === "hour" )
      return 23
    if( field === "minute" )
      return 59
    if( field === "year" )
      return date_picker.latest.year
    if( field === "month" )
      return date_picker.shownYear === date_picker.latest.year ? date_picker.latest.month : 12
    const last_day = date_picker.daysInMonth( date_picker.shownYear, date_picker.shownMonth )
    return date_picker.shownYear === date_picker.latest.year && date_picker.shownMonth === date_picker.latest.month
      ? Math.min( date_picker.latest.day, last_day ) : last_day
  }

  function shownValue( field )
  {
    if( field === "hour" )
      return date_picker.shownHour
    if( field === "minute" )
      return date_picker.shownMinute
    return field === "year" ? date_picker.shownYear : field === "month" ? date_picker.shownMonth : date_picker.shownDay
  }

  function valueText( field, value )
  {
    if( field === "hour" || field === "minute" )
      return date_picker.twoDigits( value )
    return field === "month" ? date_picker.locale.standaloneMonthName( value - 1, Locale.LongFormat ) : "" + value
  }

  /** Shows year/month/day on the wheels, each moved inside what the other two allow: a day the month lacks becomes its last. */
  function show( year, month, day )
  {
    date_picker.wantedMonth = month
    date_picker.wantedDay = day
    date_picker.showWanted( year )
  }

  /** Shows year with wantedMonth and wantedDay, each moved inside what the others allow -- wantedMonth and wantedDay stay. */
  function showWanted( year )
  {
    const month = date_picker.wantedMonth
    const day = date_picker.wantedDay
    date_picker.shownYear = Math.max( date_picker.firstValue( "year" ), Math.min( date_picker.lastValue( "year" ), year ) )
    date_picker.shownMonth = Math.max( date_picker.firstValue( "month" ), Math.min( date_picker.lastValue( "month" ), month ) )
    date_picker.shownDay = Math.max( date_picker.firstValue( "day" ), Math.min( date_picker.lastValue( "day" ), day ) )
    date_picker.syncWheels()
  }

  /**
   * Shows field's value changed to value, the other two kept where they can be.
   *
   * **The day and the month are the ones chosen, not the ones shown**: a
   * flick from January to December passes February, and a day 31 clamped
   * to 28 there must be 31 again in December.
   */
  function showValue( field, value )
  {
    if( field === "hour" || field === "minute" )
    {
      if( field === "hour" )
        date_picker.shownHour = value
      else
        date_picker.shownMinute = value
      date_picker.syncWheels()
      return
    }
    if( field === "month" )
      date_picker.wantedMonth = value
    else if( field === "day" )
    {
      date_picker.wantedMonth = date_picker.shownMonth
      date_picker.wantedDay = value
    }
    date_picker.showWanted( field === "year" ? value : date_picker.shownYear )
  }

  /** Shows iso_text if the bounds allow it, else the nearer bound; "" or a text that does not read shows startDate. */
  function showDate( iso_text )
  {
    let parts = date_picker.parse( iso_text ) || date_picker.parse( date_picker.startDate ) || date_picker.latest
    if( date_picker.dayNumber( parts ) < date_picker.dayNumber( date_picker.earliest ) )
      parts = date_picker.earliest
    else if( date_picker.dayNumber( parts ) > date_picker.dayNumber( date_picker.latest ) )
      parts = date_picker.latest
    date_picker.show( parts.year, parts.month, parts.day )
  }

  function syncWheels()
  {
    date_picker.syncing = true
    for( const field in date_picker.wheels )
    {
      const wheel = date_picker.wheels[ field ]
      const first = date_picker.firstValue( field )
      const count = date_picker.lastValue( field ) - first + 1
      const index = date_picker.shownValue( field ) - first
      const moved = wheel.model !== count || wheel.currentIndex !== index || wheel.firstValue !== first
      wheel.firstValue = first
      if( wheel.model !== count )
        wheel.model = count
      if( wheel.currentIndex !== index )
        wheel.currentIndex = index
      if( moved && !wheel.moving )
        wheel.positionViewAtIndex( index, Tumbler.Center )
    }
    date_picker.syncing = false
  }

  /** One step up (-1) or down (+1) on field's wheel, stopping at its ends. */
  function step( field, delta )
  {
    const value = date_picker.shownValue( field ) + delta
    if( value >= date_picker.firstValue( field ) && value <= date_picker.lastValue( field ) )
      date_picker.showValue( field, value )
  }

  /** A digit typed on a wheel: the day or the month (by its number: "9" is September, "1" "2" December) as it is typed, the year once all four digits are. */
  function typeDigit( field, digit )
  {
    type_ahead_timer.restart()
    if( date_picker.typedField !== field )
    {
      date_picker.typedField = field
      date_picker.typedText = ""
    }
    const in_range = value => value >= date_picker.firstValue( field ) && value <= date_picker.lastValue( field )
    if( field === "year" )
    {
      date_picker.typedText += digit
      if( date_picker.typedText.length < 4 )
        return
      const year = parseInt( date_picker.typedText, 10 )
      date_picker.typedText = ""
      if( in_range( year ) )
        date_picker.showValue( field, year )
      return
    }

    const longer = parseInt( date_picker.typedText + digit, 10 )
    if( date_picker.typedText.length > 0 && in_range( longer ) )
    {
      date_picker.typedText += digit
      date_picker.showValue( field, longer )
    }
    else if( in_range( parseInt( digit, 10 ) ) )
    {
      date_picker.typedText = digit
      date_picker.showValue( field, parseInt( digit, 10 ) )
    }
    else
      date_picker.typedText = digit === "0" ? "0" : ""
  }

  /** A letter typed on the month wheel: the next month the wheel has whose name starts with it. */
  function typeLetter( letter )
  {
    const first = date_picker.firstValue( "month" )
    const count = date_picker.lastValue( "month" ) - first + 1
    const wanted = letter.toLocaleLowerCase()
    for( let offset = 1; offset <= count; ++offset )
    {
      const month = first + ( date_picker.shownMonth - first + offset ) % count
      if( date_picker.valueText( "month", month ).toLocaleLowerCase().startsWith( wanted ) )
      {
        date_picker.showValue( "month", month )
        return
      }
    }
  }

  function accept()
  {
    if( date_picker.withTime )
    {
      date_picker.hour = date_picker.shownHour
      date_picker.minute = date_picker.shownMinute
    }
    date_picker.date = date_picker.shownDate
    date_picker.close()
    date_picker.edited()
  }

  function clearDate()
  {
    date_picker.date = ""
    date_picker.close()
    date_picker.edited()
  }

  // The zones the system keeps for itself -- the status bar, the home
  // indicator, Android's gesture handle or three-button bar, a notch on
  // one side in landscape -- read on the overlay, which spans the whole
  // window and is there before any popup, so it never keeps a stale
  // zero (a test proves it with a picker opened before and after the
  // inset changes).
  readonly property real insetTop: Overlay.overlay ? Overlay.overlay.SafeArea.margins.top : 0
  readonly property real insetBottom: Overlay.overlay ? Overlay.overlay.SafeArea.margins.bottom : 0
  readonly property real insetLeft: Overlay.overlay ? Overlay.overlay.SafeArea.margins.left : 0
  readonly property real insetRight: Overlay.overlay ? Overlay.overlay.SafeArea.margins.right : 0
  readonly property real overlayWidth: Overlay.overlay ? Overlay.overlay.width : 360
  readonly property real overlayHeight: Overlay.overlay ? Overlay.overlay.height : 640

  /** Around the popup in the middle, and above the panel from the bottom: the dim stays visible there. */
  readonly property int outerMargin: 16

  /**
   * Five rows when they fit between the zones the system keeps, else three
   * -- a phone in landscape. The rest of the height is title, buttons and
   * paddings, which never shrink.
   */
  readonly property int rowCount:
  {
    const header = header_row.visible ? header_row.implicitHeight + content_column.spacing : 0
    const time = date_picker.withTime ? content_column.spacing : 0
    const chrome = topPadding + bottomPadding + header + time + button_row.implicitHeight + content_column.spacing
    const available = date_picker.wide ? date_picker.overlayHeight - date_picker.insetTop - date_picker.insetBottom - 2 * date_picker.outerMargin
                                       : date_picker.overlayHeight - date_picker.insetTop - date_picker.outerMargin
    const wheel_rows = date_picker.withTime ? 2 : 1
    return available - chrome >= 5 * date_picker.rowHeight * wheel_rows ? 5 : 3
  }

  parent: Overlay.overlay
  modal: true
  focus: true
  closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
  topPadding: 16
  // A panel from the bottom: at least 24 from the window's edge, and 16
  // above a zone the system keeps. Its sides keep clear of a notch.
  bottomPadding: date_picker.wide ? 16 : Math.max( 24, date_picker.insetBottom + 16 )
  leftPadding: 16 + ( date_picker.wide ? 0 : date_picker.insetLeft )
  rightPadding: 16 + ( date_picker.wide ? 0 : date_picker.insetRight )
  // **Deliberately as wide as the title needs, past 400**: the title stays centred between two margins as wide as Clear, so a long
  // title (or a large font, an iPad's) in a 400 popup was cut with the whole window free beside it. Only the window bounds it;
  // only a phone's panel, as wide as the window already, may elide it.
  readonly property real titleWidth: title_label.visible
    ? title_label.implicitWidth + ( clear_button.visible ? 2 * ( clear_button.implicitWidth + 8 ) : 0 ) + leftPadding + rightPadding
    : 0
  width: date_picker.wide
    ? Math.min( Math.max( 400, Math.ceil( date_picker.titleWidth ) ),
                date_picker.overlayWidth - date_picker.insetLeft - date_picker.insetRight - 2 * date_picker.outerMargin )
    : date_picker.overlayWidth
  x: date_picker.wide
    ? date_picker.insetLeft + Math.round( ( date_picker.overlayWidth - date_picker.insetLeft - date_picker.insetRight - width ) / 2 )
    : 0
  y: date_picker.wide
    ? date_picker.insetTop + Math.max( 0, Math.round( ( date_picker.overlayHeight - date_picker.insetTop - date_picker.insetBottom - height ) / 2 ) )
    : date_picker.overlayHeight - height

  onAboutToShow:
  {
    date_picker.typedText = ""
    date_picker.shownHour = Math.max( 0, Math.min( 23, date_picker.hour ) )
    date_picker.shownMinute = Math.max( 0, Math.min( 59, date_picker.minute ) )
    date_picker.showDate( date_picker.date )
  }
  onOpened:
  {
    date_picker.syncWheels() // the wheels have their size now
    const first_wheel = date_picker.wheels[ date_picker.fieldOrder[ 0 ] ]
    if( first_wheel )
      first_wheel.forceActiveFocus()
  }
  onEarliestChanged: date_picker.showWanted( date_picker.shownYear )
  onLatestChanged: date_picker.showWanted( date_picker.shownYear )

  Timer
  {
    id: type_ahead_timer
    interval: 1200
    onTriggered: date_picker.typedText = ""
  }

  // A panel from the bottom has its top corners round and its bottom ones
  // square against the window's edge; the popup is a card.
  background: Rectangle
  {
    color: theme.surfaceColor
    radius: theme.cardRadius
    border.width: date_picker.wide ? 1 : 0
    border.color: theme.dividerColor

    Rectangle
    {
      visible: !date_picker.wide
      anchors.left: parent.left
      anchors.right: parent.right
      anchors.bottom: parent.bottom
      height: theme.cardRadius
      color: theme.surfaceColor
    }
  }

  // A Tumbler for one field: its model is a count, value = firstValue + index.
  component Wheel: Tumbler
  {
    id: wheel

    required property string modelData
    readonly property string field: modelData
    property int firstValue: 1

    objectName: field + "Wheel"
    Layout.fillWidth: true
    Layout.preferredWidth: field === "month" ? 2 : 1
    Layout.preferredHeight: wheel.visibleItemCount * date_picker.rowHeight
    visibleItemCount: date_picker.rowCount
    wrap: false
    focusPolicy: Qt.StrongFocus
    activeFocusOnTab: true
    Accessible.name: field === "day" ? qsTr( "Day" ) : field === "month" ? qsTr( "Month" ) : field === "year" ? qsTr( "Year" )
                   : field === "hour" ? qsTr( "Hour" ) : qsTr( "Minute" )
    // A screen reader's adjust gesture steps as the keys do: a move of
    // currentIndex that is not a drag would be put back (see below).
    Accessible.onIncreaseAction: date_picker.step( field, 1 )
    Accessible.onDecreaseAction: date_picker.step( field, -1 )

    // Only a drag or a flick is the user's: a Tumbler also moves its
    // currentIndex by itself while its size settles (a view that keeps the
    // chosen row in its middle band), and such a move is put back.
    onCurrentIndexChanged:
    {
      if( date_picker.syncing || currentIndex < 0 )
        return
      if( moving )
        date_picker.showValue( field, firstValue + currentIndex )
      else if( date_picker.opened && height > 0 )
        Qt.callLater( date_picker.syncWheels )
    }
    // The view follows currentIndex only once it has its size: until then
    // it keeps the first rows in the band whatever currentIndex says.
    onHeightChanged:
    {
      if( !moving && currentIndex >= 0 )
        Qt.callLater( wheel.positionViewAtIndex, currentIndex, Tumbler.Center )
    }
    onMovingChanged:
    {
      if( !moving && !date_picker.syncing && currentIndex >= 0 )
        date_picker.showValue( field, firstValue + currentIndex )
    }

    Keys.onUpPressed: date_picker.step( field, -1 )
    Keys.onDownPressed: date_picker.step( field, 1 )
    Keys.onReturnPressed: date_picker.accept()
    Keys.onEnterPressed: date_picker.accept()
    Keys.onPressed: ( event ) =>
    {
      if( event.text.length !== 1 || ( event.modifiers & ~( Qt.ShiftModifier | Qt.KeypadModifier ) ) !== 0 )
        return
      if( event.text >= "0" && event.text <= "9" )
      {
        date_picker.typeDigit( field, event.text )
        event.accepted = true
      }
      else if( field === "month" && event.text.toLocaleLowerCase() !== event.text.toLocaleUpperCase() )
      {
        date_picker.typeLetter( event.text )
        event.accepted = true
      }
    }

    // One notch, one step: the wheel under a mouse moves as the keys do,
    // never by a pixel distance a trackpad and a mouse would disagree on.
    // On an Item above the view, which would take the wheel event first.
    Item
    {
      anchors.fill: parent
      z: 1

      WheelHandler
      {
        property real pending: 0
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        onWheel: ( event ) =>
        {
          pending += event.angleDelta.y
          while( Math.abs( pending ) >= 120 )
          {
            date_picker.step( wheel.field, pending > 0 ? -1 : 1 )
            pending += pending > 0 ? -120 : 120
          }
          event.accepted = true
        }
      }
    }

    delegate: PlainLabel
    {
      required property int index
      text: date_picker.valueText( wheel.field, wheel.firstValue + index )
      horizontalAlignment: Text.AlignHCenter
      verticalAlignment: Text.AlignVCenter
      elide: Text.ElideRight
      font.pointSize: theme.fontSizeBody
      color: theme.textPrimaryColor
      opacity: 1.0 - Math.min( 0.75, Math.abs( Tumbler.displacement ) / ( wheel.visibleItemCount / 2 ) )
    }

    // The keyboard's focus, drawn on the band the chosen value sits on.
    Rectangle
    {
      z: 1
      visible: wheel.visualFocus
      anchors.left: parent.left
      anchors.right: parent.right
      anchors.verticalCenter: parent.verticalCenter
      height: date_picker.rowHeight
      color: "transparent"
      radius: theme.chipRadius
      border.width: 2
      border.color: theme.accentColor
    }
  }

  readonly property int rowHeight: Math.max( 36, Math.round( theme.touchTargetSize * 0.8 ) )

  contentItem: ColumnLayout
  {
    id: content_column
    spacing: 12

    Keys.onReturnPressed: date_picker.accept()
    Keys.onEnterPressed: date_picker.accept()

    // The title, and Clear where the value may be none: at the header's end, never beside OK, where a tap meant for it would
    // empty the date -- and on no line of its own, which a phone on its side cannot spare from the wheels.
    // **Deliberately the title's height, not Clear's**: Clear is a word alone ("text"), its touch target centred on the
    // title and reaching into the padding above and the spacing below, as a phone's sheet puts a word beside its title.
    // A line as tall as the touch target cost a phone on its side its five rows.
    Item
    {
      id: header_row
      Layout.fillWidth: true
      visible: date_picker.title.length > 0 || date_picker.clearable
      implicitHeight: Math.max( title_label.visible ? title_label.implicitHeight : 0,
                                clear_button.visible ? clear_button.implicitHeight - 2 * Math.min( date_picker.topPadding, content_column.spacing ) : 0 )

      PlainLabel
      {
        id: title_label
        objectName: "datePickerTitle"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        // As far from both sides as Clear is wide, so the title stays in the middle.
        anchors.leftMargin: clear_button.visible ? clear_button.width + 8 : 0
        anchors.rightMargin: anchors.leftMargin
        visible: date_picker.title.length > 0
        text: date_picker.title
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideRight
        font.bold: true
        font.pointSize: theme.fontSizeBody + 1 // PageHeader's title
        color: theme.textPrimaryColor
      }

      ActionButton
      {
        id: clear_button
        objectName: "clearButton"
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        visible: date_picker.clearable
        kind: "text"
        text: qsTr( "Clear" )
        Keys.onReturnPressed: clicked()
        Keys.onEnterPressed: clicked()
        onClicked: date_picker.clearDate()
      }
    }

    Item
    {
      Layout.fillWidth: true
      implicitHeight: wheel_row.implicitHeight

      // The band the chosen day, month and year sit on.
      Rectangle
      {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        height: date_picker.rowHeight
        radius: theme.chipRadius
        color: theme.accentSoftColor
      }

      RowLayout
      {
        id: wheel_row
        anchors.left: parent.left
        anchors.right: parent.right
        spacing: 4

        Repeater
        {
          model: date_picker.fieldOrder
          delegate: Wheel {}
          onItemAdded: ( index, item ) =>
          {
            date_picker.wheels[ item.field ] = item
            date_picker.syncWheels()
          }
          onItemRemoved: ( index, item ) =>
          {
            if( date_picker.wheels[ item.field ] === item )
              delete date_picker.wheels[ item.field ]
          }
        }
      }
    }

    // The time's two wheels, centred under the date's, a colon between them.
    Item
    {
      Layout.alignment: Qt.AlignHCenter
      Layout.preferredWidth: Math.min( content_column.width, 200 )
      visible: date_picker.withTime
      implicitHeight: time_row.implicitHeight

      Rectangle
      {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        height: date_picker.rowHeight
        radius: theme.chipRadius
        color: theme.accentSoftColor
      }

      RowLayout
      {
        id: time_row
        anchors.left: parent.left
        anchors.right: parent.right
        spacing: 16

        Repeater
        {
          model: date_picker.withTime ? [ "hour", "minute" ] : []
          delegate: Wheel {}
          onItemAdded: ( index, item ) =>
          {
            date_picker.wheels[ item.field ] = item
            date_picker.syncWheels()
          }
          onItemRemoved: ( index, item ) =>
          {
            if( date_picker.wheels[ item.field ] === item )
              delete date_picker.wheels[ item.field ]
          }
        }
      }

      Label
      {
        textFormat: Text.PlainText
        anchors.centerIn: parent
        text: ":"
        font.pointSize: theme.fontSizeBody
        color: theme.textPrimaryColor
        Accessible.ignored: true
      }
    }

    // Cancel and OK in a page's pinned form (PinnedActionBar.qml): OK filled, the last -- at the right side by side, at the
    // bottom when the sheet is too narrow for both -- Cancel outlined, both as wide as the sheet allows.
    PinnedActionBar
    {
      id: button_row
      Layout.fillWidth: true
      keepsClearOfEdges: false // the sheet keeps its edges and its insets

      ActionButton
      {
        objectName: "cancelButton"
        Layout.fillWidth: true
        wide: true
        text: qsTr( "Cancel" )
        Keys.onReturnPressed: clicked()
        Keys.onEnterPressed: clicked()
        onClicked: date_picker.close()
      }

      ActionButton
      {
        objectName: "doneButton"
        Layout.fillWidth: true
        wide: true
        kind: "filled"
        text: qsTr( "OK" )
        Keys.onReturnPressed: clicked()
        Keys.onEnterPressed: clicked()
        onClicked: date_picker.accept()
      }
    }
  }
}
