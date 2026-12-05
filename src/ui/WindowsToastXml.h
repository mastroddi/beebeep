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

#ifndef MM_WINDOWSTOASTXML_H
#define MM_WINDOWSTOASTXML_H

#include <QString>

/**
 * @class WindowsToastXml
 * @brief The XML of BeeBEEP's Windows toast: the title, the text, the click's argument, and a request for silence.
 *
 * `<toast launch="..."><visual><binding template="ToastGeneric"><text>title</text>
 * <text>text</text></binding></visual><audio silent="true"/></toast>` --
 * the sound is BeeBEEP's own beep, never Windows' as well.
 *
 * **The title and the text come from peers** (a display name, a message),
 * so they are never pasted into a string: QXmlStreamWriter escapes them,
 * and build() first drops the characters XML 1.0 forbids (controls but
 * tab, line feed and carriage return; lone surrogates; U+FFFE, U+FFFF),
 * which a peer's text may carry and Windows' parser would refuse. **No
 * length cap**: Windows took a 10,000-character text and trimmed it to
 * four lines on screen by itself.
 *
 * Plain Qt, compiled on every desktop platform, so its tests run anywhere.
 */
class WindowsToastXml
{
public:
  WindowsToastXml() = delete;

  /**
   * @brief The toast's XML for this title, text and click argument.
   * @param title The toast's first line.
   * @param text The toast's body.
   * @param launch_argument What the click hands back to BeeBEEP, as the toast's launch attribute.
   * @param system_sound False: `<audio silent="true"/>`, BeeBEEP's beep is the one; true: no audio element, the toast's
   *        default sound.
   */
  [[nodiscard]] static QString build( const QString& title, const QString& text, const QString& launch_argument, bool system_sound = false );

  /** @brief text without the characters XML 1.0 forbids. */
  [[nodiscard]] static QString xmlSafe( const QString& text );
};

#endif // MM_WINDOWSTOASTXML_H
