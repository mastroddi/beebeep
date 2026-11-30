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

#ifndef MM_CRASHREPORTCONTROLLER_H
#define MM_CRASHREPORTCONTROLLER_H

#include <QObject>
#include <QString>
#include <QUrl>
#include <QVariantList>

#include <functional>

class CoreClient;

/**
 * @class CrashReportController
 * @brief The crash reports of a desktop (context property `crashReportController`): the notice at the start, Settings > Help's list, and Send.
 *
 * **Send sends nothing**, like "Ask for help": it makes one file, shows it selected in its folder and opens a mail to us with the
 * words saying which file to attach; the last step is the person's. **A `mailto:` cannot attach a file**, and a long link is cut
 * by some systems, so its text stays short.
 *
 * The facts are gathered on Core's thread (CoreClient::askSupportFacts()) and the file is written on a worker
 * (SupportFile::writeCrashFile()); the reports themselves are a few small files, listed on the interface's thread.
 */
class CrashReportController : public QObject
{
  Q_OBJECT
  Q_PROPERTY( QVariantList reports READ reports NOTIFY reportsChanged )
  Q_PROPERTY( bool busy READ isBusy NOTIFY busyChanged )
  Q_PROPERTY( bool noticeShown READ isNoticeShown NOTIFY noticeShownChanged )
  Q_PROPERTY( bool noticeHasSnapshot READ noticeHasSnapshot NOTIFY noticeShownChanged )
  Q_PROPERTY( QString address READ address CONSTANT )

public:
  using FileShower = std::function<bool( const QString& )>;
  using UrlOpener = std::function<bool( const QUrl& )>;

  /**
   * @param core_client The way to Core's thread.
   * @param data_folder The data folder, the reports under it.
   * @param notice_report_file The report the notice is about; empty for no notice.
   * @param parent Optional QObject parent.
   */
  CrashReportController( CoreClient& core_client, const QString& data_folder, const QString& notice_report_file, QObject* parent = nullptr );

  /** @brief Replaces the two calls that leave the application, for a test. */
  void setOpeners( FileShower show_file, UrlOpener open_url );

  /** @brief One map per report, newest first: `fileName`, `when`, `details`, `kind`, `zipName`, `zipSize`, `hasSnapshot`. */
  [[nodiscard]] QVariantList reports() const;

  /** @brief True from send() until the file is made or refused. */
  [[nodiscard]] bool isBusy() const noexcept;

  /** @brief True while the notice waits for an answer. */
  [[nodiscard]] bool isNoticeShown() const noexcept;

  /** @brief True while the notice is about a report with a memory snapshot: whether to add it is asked on the report's own screen. */
  [[nodiscard]] bool noticeHasSnapshot() const;

  /** @brief Where a crash report is mailed. */
  [[nodiscard]] static QString address();

  /** @brief The `mailto:` link for file_name: the address, the same subject in every language, the words saying what to attach. */
  [[nodiscard]] static QUrl mailUrl( const QString& file_name );

  /** @brief Reads the folder again. */
  Q_INVOKABLE void refresh();

  /**
   * @brief Makes the file of report_file_name, shows it, opens the mail; refused while one is being made. The notice goes too when it is about that report.
   * @param report_file_name The report.
   * @param include_snapshot Whether its memory snapshot goes in: only ever by the person's tick.
   */
  Q_INVOKABLE void send( const QString& report_file_name, bool include_snapshot = false );

  /** @brief The notice's Send: the report it is about. */
  Q_INVOKABLE void sendNoticeReport();

  /** @brief The notice's Not now: it does not come back, the report stays in the list. */
  Q_INVOKABLE void dismissNotice();

  /** @brief Removes a report and the file made from it (CrashReportStore::remove()). */
  Q_INVOKABLE void deleteReport( const QString& report_file_name );

  /** @brief Shows the file Send saved last, selected in its folder; before any Send, opens the reports' folder. */
  Q_INVOKABLE void openFolder();

signals:
  void reportsChanged();
  void busyChanged();
  void noticeShownChanged();

  /** @brief The file is written: its name, to say. */
  void fileMade( const QString& file_name );

  /** @brief What the person must be told instead of fileMade(): the file could not be written, its snapshot stayed out, or no mail program took the link. The sentence to show, translated. */
  void failed( const QString& sentence );

private:
  void setBusy( bool busy );

  CoreClient& m_coreClient;
  QString m_dataFolder;
  QString m_noticeReportFile;
  bool m_busy{ false };
  QVariantList m_reports;
  FileShower m_showFile;
  UrlOpener m_openUrl;
};

#endif // MM_CRASHREPORTCONTROLLER_H
