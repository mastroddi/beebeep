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

#ifndef MM_CRASHREPORTENTRY_H
#define MM_CRASHREPORTENTRY_H

#include <QDateTime>
#include <QString>

/**
 * @struct CrashReportEntry
 * @brief One report of the crashes folder, as a list shows it.
 */
struct CrashReportEntry
{
  QString fileName;      /**< `crash-yyyyMMdd-HHmmss.json`. */
  QString path;          /**< Its full path. */
  QDateTime madeAt;      /**< When the report was made, read from its name. */
  QString version;       /**< The version of the run it tells of; empty for a marker that could not be read. */
  QString kind;          /**< CrashReportStore::c_kindDidNotEnd or c_kindTeardownOverran. */
  qint64 sizeBytes{ 0 }; /**< The report's size. */
  QString zipPath;       /**< The file Send made from it, when that file is still there; empty otherwise. */
  qint64 zipBytes{ 0 };  /**< That file's size. */
  bool hasSnapshot{ false }; /**< A memory snapshot of that run is on this machine (CrashSnapshot). */
};

#endif // MM_CRASHREPORTENTRY_H
