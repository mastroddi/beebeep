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
import QtQuick.Templates as T

// One row inside a SettingsSection card: an accent-soft icon tile, a title
// over an optional subtitle (both wrap -- a translated label must never run
// off a phone's edge), then either a value with a chevron (a row that opens
// a sub-page: set navigates and handle clicked) or whatever control is put
// in the trailing slot (a Switch). The bottom divider is managed by the
// enclosing SettingsSection.
//
// **The value goes under the title when the two do not fit side by side**,
// as iOS's Settings does at its large text sizes: beside, only when the
// value fits whole in 40 % of the row and the title's longest word fits in
// what is left; under, whole and wrapped, never elided. Measured on one
// line, never on the labels laid out (their widths depend on it). A word
// still wider than its column breaks inside itself rather than run under
// what follows.
//
// A row that navigates is a button for the keyboard and the assistive
// tools too: Tab reaches it, Enter or Space opens it, its name is its title.
// selected lights it as the one whose page is open beside the list (a
// wide Settings); there the chevron goes (showsChevron), since the lit row
// says it, as an iPad's sidebar does.
//
// **Set by the administrator** (lockedByAdministrator, beebeep.rc): the row
// greyed, its leading tile at half, its trailing control disabled, and
// the administrator's icon before it in place of a caption; "Set by your administrator." shows on
// a hover (a computer) or for a few seconds after a tap anywhere on the
// row (a phone, as Android's "disabled by admin"), and a screen reader
// reads it first in the row's description. **Deliberately enabled**: a
// disabled row takes no tap nor hover, and the words would never show.
// The icon, the grey and the words say it together: never colour alone.
//
// **Not to be had here** (unavailableBecause, why in a sentence): greyed and
// disabled as the administrator's, with no mark and nothing on a tap -- the
// page shows the reason, as this row's own subtitle or once for its card.
// Tab still reaches the row, and a screen reader reads the reason first.
// Both at once, the administrator being why: the mark too, with its words
// on a tap, and the reason read in their place.
//
// **A Control, not a plain Item**: it says how the focus came to it
// (focusReason), so the page brings it into sight for the keyboard alone.
T.Control
{
  id: settings_row

  /** File stem under assets/icons/ for the tile; empty for no tile. */
  property string iconName
  property string title
  property string subtitle
  /** A word beside the title, in a pill -- about the option, not its name ("Experimental"); empty for none. */
  property string tag
  /** Right-aligned secondary text -- the current choice of a row that opens a sub-page. */
  property string value
  /** The value's color -- secondary text unless something needs attention (a network not classified yet). */
  property color valueColor: theme.textSecondaryColor
  /** True for a row that opens something: shows the chevron, presses on the whole row, emits clicked(). */
  property bool navigates: false
  /** The chevron of a row that navigates; off where the lit row already says where it leads. */
  property bool showsChevron: navigates
  /** The row whose page is open beside the list: lit in the accent-soft colour. */
  property bool selected: false
  /** A destructive action (leave group): title and icon in dangerColor. */
  property bool destructive: false
  /** The subtitle's color -- secondary text unless it warns (dangerColor, with the alert icon: never the colour alone). */
  property color subtitleColor: theme.textSecondaryColor
  /** Managed by SettingsSection -- off on the card's last visible row. */
  property bool showDivider: true
  /** Managed by SettingsSection -- on for the card's first visible row: a lit ground takes the card's top corners. */
  property bool firstInCard: false
  property bool dividerHooked: false
  /** Set by the administrator (beebeep.rc): greyed, the trailing control disabled, the icon and its words on a hover or a tap. */
  property bool lockedByAdministrator: false
  /** Why the option cannot be had here at all, in a sentence; empty when it can. The trailing control is disabled, and the row opens nothing. */
  property string unavailableBecause
  readonly property bool unavailable: unavailableBecause.length > 0
  /** Greyed, its trailing control disabled: the administrator's, or not to be had here. */
  readonly property bool heldBack: lockedByAdministrator || unavailable
  /** The row opens a page when pressed. */
  readonly property bool opens: navigates && !unavailable
  /** The administrator's words, shown now: hovered, or tapped a moment ago. */
  readonly property bool administratorNoteShown: administrator_mark.explanationShown
  /** A control on the right, typically a Switch. */
  property alias trailing: trailing_slot.data
  /** The value under the title: it does not fit beside it. */
  readonly property bool valueBelow: value.length > 0
                                     && ( value_metrics.advanceWidth > width * 0.4
                                          || settings_row.longestTitleWord > settings_row.titleRoom - value_metrics.advanceWidth - content_row.spacing )
  /** The title's column with no value beside it: the row less its margins, the icon tile, the chevron and the trailing control. */
  readonly property real titleRoom: width - content_row.anchors.leftMargin - content_row.anchors.rightMargin
                                    - ( iconName.length > 0 ? 32 + content_row.spacing : 0 )
                                    - ( opens && showsChevron ? 18 + content_row.spacing : 0 )
                                    - ( trailing_slot.implicitWidth > 0 ? trailing_slot.implicitWidth + content_row.spacing : 0 )
                                    - ( lockedByAdministrator ? administrator_mark.size + content_row.spacing : 0 )
  /**
   * The tag under the title: the title's widest word, the tag and the grid's two gaps do not fit in the title's
   * column side by side. **Two gaps**: beside, the spacer after the tag is a column of its own and the grid puts its
   * 8 px before it too; counting one, a word within 8 px of the edge kept the tag beside and was squeezed.
   */
  readonly property bool tagBelow: tag.length > 0 && longestTitleWord + 2 * 8 + tag_pill.implicitWidth > titleRoom
  /** The title's widest word, on one line. */
  readonly property real longestTitleWord:
  {
    // Read for the binding: advanceWidth() is a call, which a binding does not follow, and the title's
    // font may come after the first pass (FluentWinUI3 sets its own once the row is in the window).
    title_font_metrics.font
    let widest = 0
    for( const word of title.split( /\s+/ ) )
      widest = Math.max( widest, title_font_metrics.advanceWidth( word ) )
    return widest
  }
  /** The tallest trailing control as it is drawn: a ToggleSwitch's tap runs past its track into the row's own margins, never making the row taller. */
  readonly property real trailingDrawnHeight:
  {
    let tallest = 0
    for( const child of trailing_slot.children )
      if( child.visible )
        tallest = Math.max( tallest, child.drawnHeight ?? child.implicitHeight )
    return tallest
  }

  signal clicked()

  /** Shows the administrator's words for a few seconds: the touch's way, and the keyboard's. */
  function showAdministratorNote()
  {
    administrator_mark.show()
  }

  /** A tap, a key or a screen reader's press: the administrator's words, nothing on a row not to be had here, else clicked(). */
  function press()
  {
    if( settings_row.lockedByAdministrator )
      settings_row.showAdministratorNote()
    else if( !settings_row.unavailable )
      settings_row.clicked()
  }

  FontMetrics
  {
    id: title_font_metrics
    font: title_label.font
  }

  TextMetrics
  {
    id: value_metrics
    text: settings_row.value
    font: value_label.font
  }

  Layout.fillWidth: true
  // What is seen, not content_row's own height (which counts a switch's whole tap).
  implicitHeight: Math.max( theme.touchTargetSize + 8,
                            Math.max( title_column.implicitHeight,
                                      value_label.visible ? value_label.implicitHeight : 0,
                                      iconName.length > 0 ? 32 : 0,
                                      trailingDrawnHeight ) + 20 )
  activeFocusOnTab: settings_row.opens || settings_row.heldBack
  Keys.onReturnPressed: settings_row.press()
  Keys.onEnterPressed: settings_row.press()
  Keys.onSpacePressed: settings_row.press()

  Accessible.role: settings_row.opens ? Accessible.Button : Accessible.StaticText
  Accessible.name: ( settings_row.tag.length > 0 ? settings_row.title + ", " + settings_row.tag : settings_row.title )
                   + ( settings_row.value.length > 0 ? ", " + settings_row.value : "" )
  Accessible.description: settings_row.unavailable
                          ? settings_row.unavailableBecause + ( settings_row.subtitle.length > 0 && settings_row.subtitle !== settings_row.unavailableBecause ? " " + settings_row.subtitle : "" )
                          : settings_row.lockedByAdministrator
                            ? administrator_mark.explanation + ( settings_row.subtitle.length > 0 ? " " + settings_row.subtitle : "" )
                            : settings_row.subtitle
  Accessible.focusable: settings_row.opens || settings_row.heldBack
  // A sidebar row, one of which is open beside it. Checked, never selected: Windows reads "selected" of a list's row alone.
  Accessible.checkable: settings_row.opens && !settings_row.showsChevron
  Accessible.checked: settings_row.selected
  Accessible.onPressAction: settings_row.opens || settings_row.lockedByAdministrator ? settings_row.press() : undefined

  // Lit or pressed: inside a card's rounded corners on its first and last row.
  Rectangle
  {
    anchors.fill: parent
    color: settings_row.selected || ( settings_row.opens && !settings_row.lockedByAdministrator && press_area.pressed ) ? theme.accentSoftColor : "transparent"
    topLeftRadius: settings_row.firstInCard ? theme.cardRadius : 0
    topRightRadius: topLeftRadius
    bottomLeftRadius: settings_row.showDivider ? 0 : theme.cardRadius
    bottomRightRadius: bottomLeftRadius
  }

  MouseArea
  {
    id: press_area
    anchors.fill: parent
    enabled: settings_row.opens || settings_row.lockedByAdministrator
    hoverEnabled: settings_row.lockedByAdministrator
    // Locked, a tap only says why: whatever the row would do is the administrator's.
    onClicked: settings_row.press()
  }

  RowLayout
  {
    id: content_row
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.verticalCenter: parent.verticalCenter
    anchors.leftMargin: 14
    anchors.rightMargin: 14
    spacing: 12

    Rectangle
    {
      objectName: "settingsRowIconTile"
      visible: settings_row.iconName.length > 0
      // Held back: the tile and its icon at half, as the disabled switch beside it; the administrator's mark stays whole.
      opacity: settings_row.heldBack ? 0.5 : 1
      Layout.preferredWidth: 32
      Layout.preferredHeight: 32
      Layout.alignment: Qt.AlignVCenter
      radius: theme.iconTileRadius
      color: settings_row.destructive ? Qt.alpha( theme.dangerColor, 0.12 ) : theme.accentSoftColor

      Icon
      {
        anchors.centerIn: parent
        name: settings_row.iconName
        size: 18
        color: settings_row.destructive ? theme.dangerColor : theme.accentColor
      }
    }

    ColumnLayout
    {
      id: title_column
      Layout.fillWidth: true
      spacing: 2

      // The title, and the tag beside it when there is one: a word about the
      // option ("Experimental"), never part of its name. Under the title
      // when its widest word and the tag do not fit side by side: a word is
      // never broken to keep the tag beside it.
      GridLayout
      {
        Layout.fillWidth: true
        columns: settings_row.tagBelow ? 1 : 3
        columnSpacing: 8
        rowSpacing: 2

        PlainLabel
        {
          id: title_label
          objectName: "settingsRowTitle"
          // **Deliberately never read from the column's width**: the column
          // takes its own from this row, so a title bound to it is a circle
          // the layout settles at zero -- the title squeezed to nothing and
          // the row's spare room spread around it, without a warning. With
          // a tag beside it the title is as wide as its text and no wider,
          // the spacer after the tag takes the rest; short of room it wraps.
          // Rounded up: capped at a fractional implicitWidth the layout
          // settles it a fraction short, and its one word breaks.
          Layout.fillWidth: true
          Layout.maximumWidth: settings_row.tag.length > 0 && !settings_row.tagBelow ? Math.ceil( implicitWidth ) : Number.POSITIVE_INFINITY
          text: settings_row.title
          horizontalAlignment: Text.AlignLeft // leading edge: mirrored right-to-left, whatever the text's own script
          wrapMode: Text.Wrap // by word, and inside a word only when it alone is wider than the column
          // A disabled row (e.g. an option that depends on a switch above
          // it) greys its text out like any disabled control.
          color: !settings_row.enabled || settings_row.heldBack ? theme.textDisabledColor : settings_row.destructive ? theme.dangerColor : theme.textPrimaryColor
        }

        // The honey pill of LegacyTag, whose colours keep their contrast in both themes.
        Rectangle
        {
          id: tag_pill
          objectName: "settingsRowTag"
          visible: settings_row.tag.length > 0
          Layout.alignment: Qt.AlignVCenter
          implicitWidth: tag_label.implicitWidth + 12
          implicitHeight: tag_label.implicitHeight + 2
          radius: height / 2
          color: theme.honeySoftColor
          Accessible.ignored: true // said with the row's name and the switch's description

          PlainLabel
          {
            id: tag_label
            anchors.centerIn: parent
            text: settings_row.tag
            font.pointSize: theme.fontSizeCaption
            font.weight: Font.DemiBold
            color: theme.textOnHoneyColor
          }
        }

        Item
        {
          Layout.fillWidth: true
          visible: settings_row.tag.length > 0 && !settings_row.tagBelow
        }
      }

      PlainLabel
      {
        objectName: "settingsRowValueBelow"
        Layout.fillWidth: true
        visible: settings_row.valueBelow
        text: settings_row.value
        horizontalAlignment: Text.AlignLeft
        wrapMode: Text.Wrap
        color: settings_row.unavailable ? theme.textDisabledColor : settings_row.valueColor
      }

      PlainLabel
      {
        Layout.fillWidth: true
        visible: text.length > 0
        text: settings_row.subtitle
        horizontalAlignment: Text.AlignLeft
        // Wrap, not WordWrap: a subtitle can be a bare network address
        // (one unbreakable token), which must fold rather than run off.
        wrapMode: Text.Wrap
        font.pointSize: theme.fontSizeCaption
        // The reason itself is read in full: never greyed with the rest.
        color: settings_row.enabled && ( !settings_row.heldBack || ( settings_row.unavailable && settings_row.subtitle === settings_row.unavailableBecause ) ) ? settings_row.subtitleColor : theme.textDisabledColor
      }
    }

    PlainLabel
    {
      id: value_label
      objectName: "settingsRowValue"
      visible: text.length > 0 && !settings_row.valueBelow
      text: settings_row.value
      color: settings_row.unavailable ? theme.textDisabledColor : settings_row.valueColor
      elide: Text.ElideRight // never seen elided: too long, it goes under the title
      Layout.maximumWidth: settings_row.width * 0.4
    }

    AdministratorMark
    {
      id: administrator_mark
      visible: settings_row.lockedByAdministrator
      Layout.alignment: Qt.AlignVCenter
      hovered: press_area.containsMouse
    }

    Row
    {
      id: trailing_slot
      spacing: 0
      enabled: !settings_row.heldBack
    }

    Icon
    {
      visible: settings_row.opens && settings_row.showsChevron
      name: "chevron-right"
      mirrorInRtl: true
      size: 18
      color: theme.textDisabledColor
    }
  }

  Rectangle
  {
    visible: settings_row.showDivider
    height: 1
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.bottom: parent.bottom
    anchors.leftMargin: settings_row.iconName.length > 0 ? 14 + 32 + 12 : 14
    color: theme.dividerColor
  }

  // The keyboard's focus (a tap never gives it): a ring inside the row in
  // the accent colour, 3:1 against the card in both themes.
  Rectangle
  {
    objectName: "focusRing"
    visible: settings_row.activeFocus
    anchors.fill: parent
    anchors.margins: 2
    radius: 4
    color: "transparent"
    border.width: 2
    border.color: theme.accentColor
  }
}
