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

#ifndef MM_BACKUPCONTROLLER_H
#define MM_BACKUPCONTROLLER_H

#include "BackupExport.h"
#include "BackupExportResult.h"

#include <QDateTime>
#include <QObject>
#include <QString>
#include <QUrl>

#include <functional>

class CoreClient;

/**
 * @class BackupController
 * @brief The backup's dialog and sheet (context property `backupController`): where the file goes, the export's progress and its end.
 *
 * **What the person sees is what is written**: the folder starts at
 * BackupTarget::defaultFolder() and the file's name is BackupTarget::newFilePath()
 * -- the moment's, " (1)" when that name is taken -- chosen again each time
 * the dialog opens (refresh()), the folder changes, and at the start, and
 * that path is the one the export writes. The export runs on Core's side; its step and
 * percentage come back through CoreClient, and its end becomes one
 * sentence (endSentence) shown where the progress was: none for a cancel.
 */
class BackupController : public QObject
{
  Q_OBJECT
  Q_PROPERTY( QString folder READ folder NOTIFY targetChanged )
  Q_PROPERTY( QString folderShown READ folderShown NOTIFY targetChanged )
  Q_PROPERTY( QUrl folderUrl READ folderUrl NOTIFY targetChanged )
  Q_PROPERTY( QString fileName READ fileName NOTIFY targetChanged )
  Q_PROPERTY( bool running READ isRunning NOTIFY stateChanged )
  Q_PROPERTY( int step READ step NOTIFY stateChanged )
  Q_PROPERTY( int percent READ percent NOTIFY stateChanged )
  Q_PROPERTY( bool ended READ hasEnded NOTIFY stateChanged )
  Q_PROPERTY( bool succeeded READ hasSucceeded NOTIFY stateChanged )
  Q_PROPERTY( QString endSentence READ endSentence NOTIFY stateChanged )

public:
  /** Shows a file in the system's file manager; true when it could. */
  using FileShower = std::function<bool( const QString& )>;

  explicit BackupController( CoreClient& core_client, QObject* parent = nullptr );

  [[nodiscard]] inline const QString& folder() const noexcept { return m_folder; }
  [[nodiscard]] QString folderShown() const;
  [[nodiscard]] QUrl folderUrl() const;
  [[nodiscard]] QString fileName() const;
  [[nodiscard]] inline bool isRunning() const noexcept { return m_running; }
  /** @return 0 while the data is copied, 1 while the file is written. */
  [[nodiscard]] inline int step() const noexcept { return m_step; }
  /** @return The bytes' percentage while the file is written; -1 while there is none to say. */
  [[nodiscard]] inline int percent() const noexcept { return m_percent; }
  [[nodiscard]] inline bool hasEnded() const noexcept { return m_ended; }
  [[nodiscard]] inline bool hasSucceeded() const noexcept { return m_succeeded; }
  [[nodiscard]] inline const QString& endSentence() const noexcept { return m_endSentence; }

  /** @brief Tests only: the moment a name is taken at; the system's clock otherwise. */
  void setClockForTest( std::function<QDateTime()> clock );
  /** @brief Tests only: what "Open folder" calls in place of FileReveal::show(). */
  void setFileShowerForTest( FileShower show_file );

  /** @brief The dialog opens: the file's name chosen again in the folder, the last end forgotten. */
  Q_INVOKABLE void refresh();

  /** @brief The person chose another folder (the folder dialog's URL). */
  Q_INVOKABLE void setFolder( const QUrl& folder_url );

  /**
   * @brief Starts the export into folder/fileName with password (blank: the file is not sealed).
   *
   * The password is handed on by move; QML's own copy of the text is the
   * field's, which the dialog clears. Nothing happens while one runs.
   */
  Q_INVOKABLE void start( const QString& password );

  /** @brief Asks the running export to stop; the sheet closes when it has. */
  Q_INVOKABLE void cancel();

  /** @brief The sheet's "Open folder" after a backup that was saved: the folder, with the file just written selected. */
  Q_INVOKABLE void revealFile();

signals:
  void targetChanged();
  void stateChanged();
  /** @brief The export ended by cancel: the sheet closes. */
  void cancelled();

private:
  void setTarget( const QString& folder );
  void onProgress( BackupExport::Step step, int percent );
  void onFinished( BackupExportResult result, qint64 needed_bytes );

  CoreClient& m_coreClient;
  QString m_folder;
  QString m_filePath;
  /**
   * The file the last export saved, what its sentence names and "Open folder" shows; empty from a start to a Done.
   * **Deliberately apart from m_filePath**, the name the next backup would take: once the file is there, that is
   * the folder's next free name, which names no file.
   */
  QString m_writtenPath;
  bool m_running = false;
  int m_step = 0;
  int m_percent = -1;
  bool m_ended = false;
  bool m_succeeded = false;
  QString m_endSentence;
  std::function<QDateTime()> m_clock; /**< See setClockForTest(). */
  FileShower m_showFile;
};

#endif // MM_BACKUPCONTROLLER_H
