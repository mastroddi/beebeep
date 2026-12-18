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

// What an empty text area without a background says: its placeholderText,
// where its first line will be written, gone at the first letter (one still
// being composed on a phone's keyboard too).
//
// **Deliberately not the style's own placeholder**: Material (Android) draws
// it inside its background's parent, so with `background: null` nothing is
// drawn at all; and given a background, it floats up to the border at the
// first touch, out of a field that clips. The field keeps its
// placeholderText, which a screen reader reads, and makes the style's copy
// transparent: placeholderTextColor: "transparent".
PlainLabel
{
  id: field_hint
  objectName: "fieldHint"

  /** The text area it lies in. */
  required property TextArea field

  x: field.leftPadding
  y: field.topPadding
  width: field.width - field.leftPadding - field.rightPadding
  height: field.height - field.topPadding - field.bottomPadding
  text: field.placeholderText
  font: field.font
  color: theme.textSecondaryColor
  elide: Text.ElideRight
  horizontalAlignment: field.effectiveHorizontalAlignment
  verticalAlignment: field.verticalAlignment // where the first letter will be
  visible: field.length === 0 && field.preeditText.length === 0
  Accessible.ignored: true // the field says it
}
