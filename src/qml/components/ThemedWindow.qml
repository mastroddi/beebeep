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
import QtQuick.Window
import QtQuick.Controls.Material

// Every window of BeeBEEP's own -- the main one, a plugin session's
// (a call, a screen share, a game) and the ring's -- is this one, so that a
// control inside follows the theme whatever window holds it, and Tab keeps
// the focus in sight in each.
// **Deliberately one file**: a window made as a plain Window drew its
// native controls with the system's palette, dark text and a white switch
// on a dark theme.
Window
{
  id: themed_window

  /** The focused control kept in sight on every page that scrolls, above the on-screen keyboard too. */
  readonly property KeyboardAvoider keyboardAvoider: KeyboardAvoider
  {
    targetWindow: themed_window
    pixelRatio: themed_window.Screen.devicePixelRatio
  }

  // The one bridge from theme.* to the active Quick Controls style, so the
  // natively-styled controls this app keeps (TextField, Menu, Dialog, Switch,
  // ...) follow the theme too. Every style but Material reads the palette a
  // Window hands down to its items; Material reads its own attached
  // properties instead -- the one deliberately isolated Material import in
  // the whole tree: inert under any other style, never an error.
  palette.window: theme.backgroundColor
  // text/windowText/buttonText per color group, never the top-level
  // palette.text etc.: those set the role in every group, Disabled included,
  // and re-apply on every theme switch, so a disabled control drew its text
  // exactly like an enabled one.
  palette.active.windowText: theme.textPrimaryColor
  palette.inactive.windowText: theme.textPrimaryColor
  palette.disabled.windowText: theme.textDisabledColor
  palette.base: theme.inputFieldColor
  palette.alternateBase: theme.surfaceColor
  palette.active.text: theme.textPrimaryColor
  palette.inactive.text: theme.textPrimaryColor
  palette.disabled.text: theme.textDisabledColor
  palette.placeholderText: theme.textSecondaryColor
  palette.button: theme.surfaceColor
  palette.active.buttonText: theme.textPrimaryColor
  palette.inactive.buttonText: theme.textPrimaryColor
  palette.disabled.buttonText: theme.textDisabledColor
  palette.highlight: theme.accentColor
  palette.highlightedText: theme.textOnAccentColor
  palette.accent: theme.accentColor
  palette.toolTipBase: theme.surfaceColor
  palette.toolTipText: theme.textPrimaryColor
  Material.theme: theme.dark ? Material.Dark : Material.Light
  Material.accent: theme.accentColor
  Material.primary: theme.headerColor
  Material.background: theme.backgroundColor
  Material.foreground: theme.textPrimaryColor
}
