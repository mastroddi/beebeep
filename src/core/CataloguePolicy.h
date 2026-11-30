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
 * From the rc file alone, never the user's ini: an office with no Internet,
 * or one that installs from files only, turns it off (`Fetch=off`), or
 * points it at its own mirror of the same signed files (`Source=`).
 */
struct CataloguePolicy
{
  /** @brief The folder read when the rc names no Source. */
  static constexpr char c_defaultSource[] = "https://www.beebeep.net/apps/";

  bool fetches{ true };                                     /**< `Fetch=off` turns it off. */
  QString source{ QString::fromLatin1( c_defaultSource ) }; /**< `Source=`: an https folder holding catalogue.json, its .sig and the files. */
};

#endif // MM_CATALOGUEPOLICY_H
