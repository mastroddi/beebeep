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
import QtQuick.Controls.impl
import "IconSource.js" as IconSource

// Every button with a word, everywhere in the interface: one look, so a
// theme restyles all of them in one place. A bare icon is IconButton's.
//
// Four kinds, the same shape:
// - "outlined" (the default): icon and word in the accent inside a thin
//   accent outline, the soft accent while pressed -- every action;
// - "filled": the shape filled with the accent, icon and word in
//   textOnAccentColor, the strong accent while pressed -- the one primary
//   action of a group;
// - "danger": outlined in the danger colour, a faint danger tint while
//   pressed, never filled -- a destructive action;
// - "text": the word alone in the accent, DemiBold at the body's size, no
//   outline but the keyboard's focus, the soft accent while pressed -- a
//   small way out beside the answers that matter, a link to the eye.
//
// As wide as its icon and word plus 12 px on each side, never below the
// touch target; the touch target tall, the panel drawn 4 px inside it top
// and bottom. `wide` is a page's main way on: the panel the whole height,
// 8 px taller than the touch target, the word in DemiBold, the icon 16 px;
// the caller gives the width (fill a column, or a preferred one). The
// corner radius and the outline's width are the theme's buttonRadius and
// buttonBorderWidth; the keyboard's focus doubles the outline, no ring
// besides. Disabled, the whole button at half opacity.
//
// **Deliberately an AbstractButton drawing its own word and icon**, never
// a style's Button: Material and FluentWinUI3 colour a Button's word from
// their own palette and add insets and shadows of their own, so a style's
// Button looks different on every platform. An AbstractButton still sits
// in a DialogButtonBox, its buttonRole kept.
//
// `text` is required: it is the accessible name too, and a screen
// reader's press is a click.
AbstractButton
{
  id: action_button
  // A press commits the word a phone's keyboard is still composing, so the action reads the whole text.
  onPressed: Qt.inputMethod.commit()

  /** File stem under assets/icons/, e.g. "check" for check.svg; empty for a word alone. */
  property string iconName
  /** "outlined", "filled", "danger" or "text". */
  property string kind: "outlined"
  /** A page's main way on: taller, the word in DemiBold, the panel the whole height. */
  property bool wide: false
  /** True for a glyph that points along the reading direction (send): the icon alone drawn mirrored under a right-to-left layout. */
  property bool mirrorInRtl: false
  /**
   * The outlined kind's colour, the word and the outline alike: the accent, unless the surface under the button has
   * its own (a warning notice gives its warning words' colour). Pressed, a faint tint of it.
   */
  property color outlinedColor: theme.accentColor
  /** How the word is cut when the button is narrower than it: a name in the word keeps both its ends with Text.ElideMiddle. */
  property int textElide: Text.ElideRight
  /**
   * The word folds onto more lines, centred, and the button grows to hold
   * them, never below panelHeight: for a page's own buttons, which the
   * largest text must never cut.
   */
  property bool folds: false
  /** The button's height while the word fits on one line. */
  property real panelHeight: wide ? theme.touchTargetSize + 8 : theme.touchTargetSize

  /**
   * A wide button's icon: the size Fusion's own Button gives it, as the
   * large buttons had before there was one component.
   */
  readonly property int wideIconSize: 16

  /** The icon's and the word's colour, from the kind. */
  readonly property color foregroundColor: kind === "filled" ? theme.textOnAccentColor
                                         : kind === "danger" ? theme.dangerColor
                                         : kind === "outlined" ? outlinedColor
                                         : theme.accentColor

  required text

  // **Deliberately rounded up**: a layout gives an item a whole number of
  // pixels, rounded down, and a word a fraction wider than its room is
  // elided ("Cl...").
  implicitWidth: Math.max( theme.touchTargetSize, Math.ceil( implicitContentWidth ) + leftPadding + rightPadding )
  // Taller than its panel only for a word larger than it, at the largest text sizes: never drawn past the outline.
  implicitHeight: Math.max( panelHeight, Math.ceil( implicitContentHeight ) + 16 )
  topInset: wide ? 0 : 4
  bottomInset: wide ? 0 : 4
  leftPadding: 12
  rightPadding: 12
  spacing: 6
  font.pointSize: wide || kind === "text" ? theme.fontSizeBody : theme.fontSizeCaption
  font.weight: wide || kind === "text" ? Font.DemiBold : Font.Normal
  icon.source: IconSource.source( iconName, theme.platform )
  icon.width: wide ? wideIconSize : theme.iconSize
  icon.height: wide ? wideIconSize : theme.iconSize
  icon.color: foregroundColor
  opacity: enabled ? 1 : 0.5

  Accessible.role: Accessible.Button
  Accessible.name: text
  Accessible.onPressAction: action_button.click()
  // In a ButtonFlow, Tab and Shift+Tab go as the row reads: only the focused
  // button may take them before the default chain does, never its row.
  Keys.onTabPressed: ( event ) => { event.accepted = action_button.parent instanceof ButtonFlow && action_button.parent.moveFocus( true ) }
  Keys.onBacktabPressed: ( event ) => { event.accepted = action_button.parent instanceof ButtonFlow && action_button.parent.moveFocus( false ) }
  onActiveFocusChanged:
  {
    if( activeFocus && action_button.parent instanceof ButtonFlow )
      action_button.parent.focusEntered( action_button, focusReason )
  }

  // The icon and the word, centred, the word elided when the button is
  // given less than they need. The implicit width from the word's own,
  // never from the Row: the word's width follows the button's.
  contentItem: Item
  {
    id: content_item
    implicitWidth: ( button_icon.visible ? button_icon.width + content_row.spacing : 0 ) + Math.ceil( button_text.implicitWidth )
    implicitHeight: content_row.implicitHeight

    Row
    {
      id: content_row
      anchors.centerIn: parent
      spacing: action_button.spacing

      IconImage
      {
        id: button_icon
        objectName: "actionButtonIcon"
        visible: action_button.icon.source.toString().length > 0
        anchors.verticalCenter: parent.verticalCenter
        width: action_button.icon.width
        height: action_button.icon.height
        source: action_button.icon.source
        sourceSize: Qt.size( action_button.icon.width, action_button.icon.height )
        color: action_button.icon.color
        mirror: action_button.mirrorInRtl && action_button.LayoutMirroring.enabled
      }

      PlainText
      {
        id: button_text
        objectName: "actionButtonText"
        anchors.verticalCenter: parent.verticalCenter
        width: Math.max( 0, Math.min( implicitWidth, content_item.width - ( button_icon.visible ? button_icon.width + content_row.spacing : 0 ) ) )
        text: action_button.text
        font: action_button.font
        color: action_button.foregroundColor
        elide: action_button.folds ? Text.ElideNone : action_button.textElide
        wrapMode: action_button.folds ? Text.Wrap : Text.NoWrap
        // Unless folding, never set: undefined resets it to Text's own, which follows the text's direction.
        horizontalAlignment: action_button.folds ? Text.AlignHCenter : undefined
      }
    }
  }

  background: Rectangle
  {
    objectName: "actionButtonPanel"
    radius: theme.buttonRadius
    color: action_button.kind === "filled" ? ( action_button.down ? theme.accentStrongColor : theme.accentColor )
         : action_button.down ? ( action_button.kind === "danger" ? Qt.alpha( theme.dangerColor, 0.12 )
                                : action_button.kind === "outlined" && !Qt.colorEqual( action_button.outlinedColor, theme.accentColor )
                                  // 8 %: the word keeps 4.5:1 on a warning notice's light ground (12 % would not)
                                  ? Qt.alpha( action_button.outlinedColor, 0.08 )
                                  : theme.accentSoftColor )
         : "transparent"
    border.width: action_button.visualFocus ? 2 * theme.buttonBorderWidth : action_button.kind === "text" ? 0 : theme.buttonBorderWidth
    // A filled one's outline is its fill, but for the keyboard's focus: the
    // accent around the accent would not be seen.
    border.color: action_button.kind === "filled" ? ( action_button.visualFocus ? theme.textPrimaryColor : color )
                : action_button.kind === "danger" ? theme.dangerColor
                : action_button.kind === "outlined" ? action_button.outlinedColor
                : theme.accentColor
  }
}
