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

#ifndef MM_RCKEY_H
#define MM_RCKEY_H

#include <QString>

/**
 * @struct RcKey
 * @brief One key of beebeep.rc: its section and its name, as the administrator writes them.
 *
 * The readers of the rc take their names from RcKeys, never spell one of
 * their own, so the list, the template beside the package and the log's
 * verdict on each line of the file cannot miss a key BeeBEEP reads.
 */
struct RcKey
{
  const char* section; /**< The `[Section]`, "Plugins/<id>" style allowed. */
  const char* key;     /**< The key inside it. */
  bool isSecret{ false }; /**< Its value is never said, in the log or in a support file (RcFile::describedLines()). */

  /** @brief "Section/Key", as QSettings takes it. */
  [[nodiscard]] QString path() const { return QString::fromLatin1( section ) + QLatin1Char( '/' ) + QString::fromLatin1( key ); }
};

#endif // MM_RCKEY_H
