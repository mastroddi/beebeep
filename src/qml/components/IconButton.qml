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
import "IconSource.js" as IconSource

// A header/toolbar icon button: one monochrome icon from assets/icons/,
// tinted through the control's own icon.color (every Quick Controls
// style recolors a template glyph that way), on a full touch target.
// `text` is required, though only the icon is displayed: it is the
// accessible name a screen reader says and voice control matches, and the
// tooltip shows the same word -- **an icon button without it is mute**, so
// creating one fails at load, naming the file. A screen reader's press
// is a click; a keyboard focus draws a ring in the accent colour.
//
// `subtle` is the other kind: an action on a value shown on the same line
// (copy it, show or hide it -- ValueField.qml, the console's address).
// **One look for all of them**: the icon smaller and grey, as a field
// draws its own, so it reads as part of the value and not as a command of
// the page; the touch target stays the full one; a press never takes the
// focus (a field being typed in keeps it, and on a phone its keyboard),
// while Tab still reaches it. Its word shows as a tooltip on hover, and
// confirm() puts the outcome there for a moment ("Copied"), opened from
// code so a tap on a phone shows it too, and says it to a screen reader:
// nothing is added to the page, nothing moves.
//
// `rowAction` is the third kind: what opens more about a row of a list --
// a person's details from Users. **Seen at a glance, as a command**: the
// accent colour at the toolbar's size, a soft accent disc under it on
// hover and press, the focus ring as everywhere. **Never subtle**: small
// and grey, it reads as decoration even where its grey keeps 4.5:1, and
// the details it opens go unfound.
//
// **Deliberately an icon alone**: a button that shows its word is an
// ActionButton, whatever its place.
ToolButton
{
  id: icon_button

  /** File stem under assets/icons/, e.g. "plus" for plus.svg. */
  property string name
  /** An action on a value on the same line: a small grey icon that never takes the focus on a press. */
  property bool subtle: false
  /** False for a subtle one that is a mouse's shortcut to an action the keyboard reaches elsewhere: no Tab stop. */
  property bool tabStop: true
  /** What opens more about a row of a list (a person's details): the accent colour, the toolbar's size, a disc on hover. */
  property bool rowAction: false
  /** False while what the button opened covers the place its hover word would take (the composer's "+" over its own menu). */
  property bool hoverWordShown: true
  property color color: rowAction ? theme.accentColor : subtle ? theme.textSecondaryColor : theme.textPrimaryColor
  /** The icon drawn: the toolbar's size, smaller for a subtle one. */
  property int iconSize: subtle ? 18 : theme.iconSize
  /** A small honey activity dot on the icon's corner -- "something is going on behind this" (file transfers in progress). */
  property bool showDot: false
  /**
   * True for a glyph that points along the reading direction (back, send):
   * drawn mirrored under a right-to-left layout, like Icon.qml's own
   * mirrorInRtl. **Deliberately a transform on the whole button**: Quick
   * Controls' icon has no mirror property, and every background here is
   * symmetric. Not for a button with showDot: the flip would undo the
   * dot's own anchor mirroring.
   */
  property bool mirrorInRtl: false
  /**
   * A number after the icon, in the unread count's own pill, widening the
   * button: the chat's Back saying how many messages wait in the other
   * chats. `text` still says it for a screen reader ("Back, 3 unread"). 0,
   * as everywhere else: the icon alone on its square target. Not with
   * showDot. "9+" past nine, so the title beside it keeps its room.
   */
  property int count: 0
  /** What the count shows: "", "3", "9+". */
  readonly property string countText: count_badge.text
  /**
   * True for a button whose own `background:` is part of its look (the
   * composer's filled send circle): that background stays shown with the
   * keyboard's focus too. False, as everywhere else: the style's panel is
   * hidden for the focus alone, the ring saying it.
   */
  property bool panelOnFocus: false

  required text

  /**
   * @brief Shows message where the button is, for a moment, and has a screen reader say it: the outcome of a subtle action ("Copied").
   */
  function confirm( message )
  {
    confirmText = message
    confirm_timer.restart()
    icon_button.Accessible.announce( message, Accessible.Polite )
  }

  /** What confirm() shows while its moment lasts. */
  property string confirmText

  display: AbstractButton.IconOnly
  Accessible.role: Accessible.Button
  Accessible.name: text
  Accessible.onPressAction: icon_button.click()
  // With a count, the icon keeps its square on the leading side and the
  // number follows it: the extra width goes to the trailing padding.
  readonly property real countWidth: countText.length > 0 ? count_badge.implicitWidth + 8 - ( theme.touchTargetSize - iconSize ) / 2 : 0
  implicitWidth: theme.touchTargetSize + Math.max( 0, countWidth )
  implicitHeight: theme.touchTargetSize
  // Both sides, or a style that pads one of them (FluentWinUI3's 11 on the left) pushes the icon off its square.
  leftPadding: padding
  rightPadding: padding + Math.max( 0, countWidth )
  icon.source: IconSource.source( name, theme.platform )
  icon.width: iconSize
  icon.height: iconSize
  // Disabled, greyed whatever its colour: a button that cannot be pressed never looks as one that can.
  icon.color: enabled ? color : theme.textDisabledColor

  Component.onCompleted:
  {
    // Set once and only for a subtle one: every other button keeps the style's own policy.
    if( subtle )
      focusPolicy = tabStop ? Qt.TabFocus : Qt.NoFocus
    // The keyboard's focus is the ring below alone: the style's own panel is
    // let through on hover and press only, never for the focus by itself
    // (Fusion drew a square frame beside the ring). Opacity, not visibility:
    // the style's own visibility rule stays as it is.
    // **Deliberately here**, once the background is final, and not as a
    // grouped `background.opacity:` binding: that reads the deferred
    // `background` while the button is still being created, so the engine
    // starts the style's background early, and a user that sets its own
    // `background:` then leaves that begun creation unfinished -- the engine
    // counts it as in progress until it is destroyed, and warns.
    if( background && !panelOnFocus )
      background.opacity = Qt.binding( () => visualFocus && !hovered && !down ? 0 : 1 )
  }

  // A row action's hover and press: a disc of the accent's soft tint under the icon, which keeps 4.5:1 on it.
  Rectangle
  {
    objectName: "rowActionDisc"
    z: -1
    visible: icon_button.rowAction && icon_button.enabled && ( icon_button.hovered || icon_button.down )
    x: ( theme.touchTargetSize - width ) / 2
    anchors.verticalCenter: parent.verticalCenter
    width: Math.min( icon_button.iconSize + 16, icon_button.height - 2 ) // inside a compact row, lower than a touch target
    height: width
    radius: width / 2
    color: theme.accentSoftColor
  }

  transform: Scale
  {
    origin.x: icon_button.width / 2
    xScale: icon_button.mirrorInRtl && icon_button.LayoutMirroring.enabled ? -1 : 1
  }

  // The tooltip: its word on hover, for every icon button -- on a computer
  // a header's icons say what they do; a touch screen has no hover and
  // shows nothing. A toolbar button waits a moment, as the style's own
  // tooltips do; a subtle one shows at once, and shows the outcome of
  // confirm() for a moment after a press -- one tooltip, so the two never
  // overlap.
  // **Inside the window by the theme's margin, whatever the style**: the
  // button at a header's right end centres its word over itself, and the
  // style's own margin (Fusion's 6 px) left it almost on the edge; a word
  // wider than the window wraps instead of leaving it. **Each edge named**:
  // the iOS style binds leftMargin, rightMargin, topMargin and bottomMargin
  // to its bubble's shadow, and an edge's own margin wins over `margins`,
  // so the word reached the window's edge on an iPhone-wide window.
  PlainToolTip
  {
    id: action_tool_tip
    objectName: "actionToolTip"
    parent: icon_button
    delay: icon_button.subtle ? 0 : 600
    visible: confirm_timer.running || ( icon_button.hovered && icon_button.hoverWordShown )
    plainText: confirm_timer.running ? icon_button.confirmText : icon_button.text
    margins: theme.popupEdgeMargin
    leftMargin: theme.popupEdgeMargin
    rightMargin: theme.popupEdgeMargin
    topMargin: theme.popupEdgeMargin
    bottomMargin: theme.popupEdgeMargin
    width: Overlay.overlay ? Math.min( implicitWidth, Overlay.overlay.width - 2 * theme.popupEdgeMargin ) : implicitWidth
  }

  Timer
  {
    id: confirm_timer
    interval: 1500
  }

  // The keyboard's focus, drawn over whatever the style shows for it: a ring
  // around the icon in the accent colour, which keeps 3:1 against every
  // surface a button sits on, in both themes.
  Rectangle
  {
    objectName: "focusRing"
    visible: icon_button.visualFocus
    x: ( theme.touchTargetSize - width ) / 2
    anchors.verticalCenter: parent.verticalCenter
    width: Math.min( icon_button.iconSize + 12, icon_button.height - 2 )
    height: width
    radius: height / 2
    color: "transparent"
    border.width: 2
    border.color: theme.accentColor
  }

  UnreadBadge
  {
    id: count_badge
    objectName: "iconButtonCount"
    count: icon_button.count
    limit: 9
    x: ( theme.touchTargetSize + icon_button.iconSize ) / 2 + 2
    anchors.verticalCenter: parent.verticalCenter
    // Said through the button's own name: the number alone would be read twice.
    Accessible.ignored: true
    // A button flipped whole by mirrorInRtl flips its number back: the
    // digits read left to right in every language.
    transform: Scale
    {
      origin.x: count_badge.width / 2
      xScale: icon_button.mirrorInRtl && icon_button.LayoutMirroring.enabled ? -1 : 1
    }
  }

  Rectangle
  {
    visible: icon_button.showDot
    width: 8
    height: 8
    radius: 4
    color: theme.honeyColor
    anchors.top: parent.top
    anchors.right: parent.right
    anchors.topMargin: ( icon_button.height - icon_button.iconSize ) / 2
    anchors.rightMargin: ( icon_button.width - icon_button.iconSize ) / 2
  }
}
