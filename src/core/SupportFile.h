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


#ifndef MM_SUPPORTFILE_H
#define MM_SUPPORTFILE_H

#include "SupportFacts.h"

#include <QByteArray>
#include <QDate>
#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>

/**
 * @class SupportFile
 * @brief The file a person makes to ask for help: one zip, `beebeep-support-<date>-<time>.zip`, written where received files go.
 *
 * **Built from a list, never from a folder copied whole**: entries() names each thing that goes in -- the version and the system,
 * the network's state and numbers, the peers seen, the settings files cleaned, the logs of the last days -- and nothing else can
 * reach the zip. Every settings file and JSON object goes through SupportRedaction, the one rule for secrets. **Nothing is
 * ever sent**: the person attaches the file to a mail or a ticket themselves.
 *
 * **The logs have two caps**, so the zip still fits in a mail: a day's file keeps c_maxLogFileBytes -- its start and
 * BeeBEEP's own lines before Qt's, as LogDayExcerpt cuts it -- and all the days together at most c_maxLogBytes, newest first;
 * an older day past the total is left out whole, and about.json names the days cut or left out. Reading the files is slow next to the rest: entries() and write() run off Core's thread, on facts gathered on it.
 */
class SupportFile
{
public:
  SupportFile() = delete;

  static constexpr qint64 c_maxLogFileBytes = 20 * 1024 * 1024; ///< one day's log, cut by LogDayExcerpt
  static constexpr qint64 c_maxLogBytes = 50 * 1024 * 1024;     ///< every day's together
  /**
   * The largest crash file. **16 MiB, not more**: a mail carries an attachment in base64, a third larger, and Gmail refuses 25 MB
   * in all: 16 MiB is about 22 MB on the wire, which leaves room for the headers and the text.
   */
  static constexpr qint64 c_maxCrashFileBytes = 16 * 1024 * 1024;

  /** @brief The file's name for a file made at made_at: `beebeep-support-yyyyMMdd-HHmmss.zip`. */
  [[nodiscard]] static QString fileName( const QDateTime& made_at );

  /** @brief Everything the zip holds, name -> bytes, in the zip's order, each already cleaned. */
  [[nodiscard]] static QList<QPair<QString, QByteArray>> entries( const SupportFacts& facts );

  /**
   * @brief Writes the zip into facts.destinationFolder: its full path, or empty when it could not be written (the reason, in
   * English, in error_text when given, and in the log).
   */
  [[nodiscard]] static QString write( const SupportFacts& facts, QString* error_text = nullptr );

  /** @brief The dated log files of folder from first_day to last_day, by name, newest first; retention's window aside, every one there is. */
  [[nodiscard]] static QStringList logFilesBetween( const QString& folder, const QDate& first_day, const QDate& last_day );

  /** @brief The name of the file made from a report: `crash-<date>-<time>.json` gives `beebeep-crash-<date>-<time>.zip`. */
  [[nodiscard]] static QString crashFileName( const QString& report_file_name );

  /**
   * @brief What one crash report's file holds: the report, and the logs of that run and the day before, newest first.
   *
   * **Cut to c_maxCrashFileBytes compressed and c_maxLogBytes of logs as they are, the report never**: the oldest day goes first, whole, then the one day left keeps fewer
   * and fewer bytes, cut by LogDayExcerpt. The report names the days left out or cut.
   * @param facts Where the logs and the report are; only the data and log folders are read.
   * @param report_file_name A report of the data folder (CrashReportStore).
   * @param include_snapshot True to add the report's memory snapshot, when it has one and the file still fits c_maxCrashFileBytes with it; the logs are never cut to make room.
   * @param snapshot_left_out Optional: set to true when the report has a snapshot, asked for, that could not go in (too large, or unreadable): it stays on this machine; false otherwise.
   */
  [[nodiscard]] static QList<QPair<QString, QByteArray>> crashEntries( const SupportFacts& facts, const QString& report_file_name, bool include_snapshot = false, bool* snapshot_left_out = nullptr );

  /**
   * @brief Writes the file of one crash report into facts.destinationFolder, in place of an earlier one of the same report.
   * @return Its full path, or empty when it could not be written (the reason, in English, in error_text when given, and in the log).
   */
  [[nodiscard]] static QString writeCrashFile( const SupportFacts& facts, const QString& report_file_name, QString* error_text = nullptr, bool include_snapshot = false, bool* snapshot_left_out = nullptr );
};

#endif // MM_SUPPORTFILE_H
