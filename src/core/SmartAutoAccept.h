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


#ifndef MM_SMARTAUTOACCEPT_H
#define MM_SMARTAUTOACCEPT_H

#include <QString>
#include <QtGlobal>

/**
 * @class SmartAutoAccept
 * @brief Decides whether a received file downloads with no tap.
 *
 * A voice note always does. Any other file does when its sender counts as
 * a Contact right now, it fits the size limit, and its type is not one
 * that runs or that the system shell reads as instructions; everything
 * else waits for the person, as a Discovered peer's file does.
 *
 * **Deliberately one list for every platform**: a file received on Linux
 * is copied to a Windows share, a `.desktop` received on Windows to a
 * Linux laptop; a type held here costs one tap. The list holds programs
 * and scripts, and the shell's own files that name another place for an
 * icon or a link (`.url`, `.lnk`, `.scf`, `.library-ms`,
 * `.searchconnector-ms`, a theme, `desktop.ini`): Explorer may read them
 * as soon as a folder is shown; and disk images, mounted at a double-click.
 *
 * **Deliberately not held**: an archive (zip, cab, 7z): it runs nothing,
 * and Explorer opens it as a folder; a PowerShell module or data file
 * (psm1, ps1xml): loaded only by a command, opened as text at a
 * double-click; a Sidebar gadget: no handler since Windows 8; a Linux
 * `.run` or `.AppImage`: it runs only with the execute bit, which a
 * received file never has.
 *
 * **Matched as Windows reads a name**: the trailing dots and spaces trimmed
 * ("x.lnk." and "x.lnk " are "x.lnk"), the last extension only, case
 * ignored; `desktop.ini` by its whole name.
 */
class SmartAutoAccept
{
public:
  /** @brief What happens to a file offer. */
  enum class Decision
  {
    Download,      ///< Downloaded at once.
    WaitStranger,  ///< Not a Contact right now, or its key change unconfirmed.
    WaitTooLarge,  ///< A Contact's, over the size limit.
    WaitType       ///< A Contact's, of a type that waits for a tap.
  };

  SmartAutoAccept() = delete;

  /**
   * @brief Decides one offer.
   * @param file_name The name as it will be saved.
   * @param file_size Its size in bytes.
   * @param is_voice_message True for a voice note: downloaded whatever the rest.
   * @param from_contact The sender is a Contact now, its key not waiting for confirmation.
   * @param max_size_mib The auto-accept limit; 0 means no limit.
   */
  [[nodiscard]] static Decision decide( const QString& file_name, qint64 file_size, bool is_voice_message, bool from_contact, int max_size_mib );

  /** @brief True when a file of this name always waits for a tap. */
  [[nodiscard]] static bool typeWaitsForATap( const QString& file_name );
};

#endif // MM_SMARTAUTOACCEPT_H
