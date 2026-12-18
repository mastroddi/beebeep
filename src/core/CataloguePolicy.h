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

#ifndef MM_CATALOGUEPOLICY_H
#define MM_CATALOGUEPOLICY_H

#include <QString>

/**
 * @struct CataloguePolicy
 * @brief The administrator's `[Catalogue]` in beebeep.rc: whether BeeBEEP reads the catalogue at all, and from where.
 *
 * From the rc file alone, never the user's ini. **No `Source=`, no
 * catalogue** (exists()): nothing is ever fetched and the interface has no
 * way to it. `Source=` names the folder to read, the site's or an office's
 * own mirror of the same signed files; `Fetch=off` turns the reading off
 * and leaves the rows, which say so.
 */
struct CataloguePolicy
{
  /**
   * @brief The folder read when the rc names no Source: none, the catalogue is not open to everybody yet.
   *
   * **The one line that opens it**: the site's folder here. Deliberately no
   * condition on the version or on a beta: it opens when its author decides.
   */
  static constexpr char c_defaultSource[] = "";

  /** @brief Whether this BeeBEEP has a catalogue at all: without a source nothing is fetched and the interface shows none. */
  [[nodiscard]] bool exists() const noexcept { return !source.isEmpty(); }

  /** @brief Whether the Mini Apps of the catalogue are offered on this platform: not on iOS, until Apple's rule on them is read; the emoji and sticker packs are everywhere. */
  [[nodiscard]] static constexpr bool offersMiniApps() noexcept
  {
#if defined( Q_OS_IOS )
    return false;
#else
    return true;
#endif
  }

  bool fetches{ true };                                     /**< `Fetch=off` turns it off. */
  QString source{ QString::fromLatin1( c_defaultSource ) }; /**< `Source=`: an https folder holding catalogue.json, its .sig and the files; empty for no catalogue. May hold a private path: a log line names its host alone. */
};

#endif // MM_CATALOGUEPOLICY_H
