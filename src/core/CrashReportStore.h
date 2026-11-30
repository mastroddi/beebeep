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

#ifndef MM_CRASHREPORTSTORE_H
#define MM_CRASHREPORTSTORE_H

#include "CrashReportEntry.h"
#include "RunMarkerFacts.h"

#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QString>

/**
 * @class CrashReportStore
 * @brief The `crashes/` folder of the data folder: one small JSON report per run that did not end, the newest c_maxReports kept.
 *
 * **Only what a person may read**: a report holds the version, the system and the times, and it is what they would attach. **What
 * the app keeps it lets you remove**: remove() takes the report and the file Send made from it, which holds logs and has no
 * other way out of the app. A file the person moved or renamed is theirs and stays.
 */
class CrashReportStore
{
public:
  CrashReportStore() = delete;

  static constexpr int c_maxReports = 5;
  static constexpr auto c_kindDidNotEnd = "didNotEnd";             ///< the run ended with no word: told to the person
  static constexpr auto c_kindTeardownOverran = "teardownOverran"; ///< asked to quit, its teardown passed the budget: ours to read, never told

  /** @brief The reports' folder under data_folder. */
  /**
   * @brief Whether a report of this kind is told to the person at the next start.
   *
   * **Deliberately only a run that ended with no word**: someone who asked to quit and saw the
   * window close has nothing to be told, so a teardown past its budget is listed and stays quiet.
   */
  [[nodiscard]] static bool asksNotice( const QString& kind );

  [[nodiscard]] static QString folder( const QString& data_folder );

  /**
   * @brief Writes the report of the run marker tells of, then keeps the newest c_maxReports.
   * @param data_folder The run's data folder, where its logs are too.
   * @param marker What its marker said; unreadable facts make a report with those fields empty.
   * @param found_at When this start found it: the report's name.
   * @param platform_facts The system's own record (CrashPlatformFacts).
   * @return The report's file name, or empty when it could not be written (the log says why).
   */
  [[nodiscard]] static QString write( const QString& data_folder, const RunMarkerFacts& marker, const QDateTime& found_at, const QJsonObject& platform_facts );

  /** @brief The reports under data_folder, newest first; empty for an empty folder name. */
  [[nodiscard]] static QList<CrashReportEntry> list( const QString& data_folder );

  /** @brief report_file_name's content, for a file a person takes away: without the path of the zip on this machine. */
  [[nodiscard]] static QJsonObject content( const QString& data_folder, const QString& report_file_name );

  /**
   * @brief Remembers in the report that zip_path was made from it, so remove() can take that file too.
   *
   * **A snapshot put in the zip leaves the snapshot folder**: its one copy is then the file the person attaches,
   * and the zip is kept no longer than the snapshot would have been (sweepSnapshotZips()).
   * @param data_folder The data folder whose reports' folder holds the report.
   * @param report_file_name A bare name, as list() gives it: anything else is refused.
   * @param zip_path The full path of the zip Send wrote from the report.
   * @param snapshot_included True when the zip holds the report's memory snapshot.
   */
  [[nodiscard]] static bool recordZip( const QString& data_folder, const QString& report_file_name, const QString& zip_path, bool snapshot_included = false );

  /**
   * @brief Removes every zip holding a memory snapshot made more than CrashSnapshot::c_keptDays before now; the reports stay.
   * @return How many zips were removed.
   */
  static int sweepSnapshotZips( const QString& data_folder, const QDateTime& now );

  /**
   * @brief Removes a report and, if it is still where it was made, the zip made from it; nothing else.
   * @param data_folder The data folder whose reports' folder holds the report.
   * @param report_file_name A bare name: anything else is refused.
   * @return True when the report is gone.
   */
  [[nodiscard]] static bool remove( const QString& data_folder, const QString& report_file_name );
};

#endif // MM_CRASHREPORTSTORE_H
