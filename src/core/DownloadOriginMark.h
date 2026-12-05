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


#ifndef MM_DOWNLOADORIGINMARK_H
#define MM_DOWNLOADORIGINMARK_H

#include <QString>

/**
 * @class DownloadOriginMark
 * @brief Marks a received file as come from outside this computer.
 *
 * On Windows the file gets the `Zone.Identifier` stream a browser writes
 * (`ZoneId=3`, the Internet zone): SmartScreen asks before running it and
 * Office opens it in Protected View. Elsewhere it does nothing.
 *
 * **Deliberately never a reason to fail a download**: a volume without
 * streams (FAT, exFAT, most sticks) cannot hold the mark; that is logged
 * once per run and the file is kept.
 */
class DownloadOriginMark
{
public:
  DownloadOriginMark() = delete;

  /** @brief Marks the file at path; false when the mark could not be written (logged once per run), true elsewhere than Windows. */
  static bool markFromOutside( const QString& path );
};

#endif // MM_DOWNLOADORIGINMARK_H
