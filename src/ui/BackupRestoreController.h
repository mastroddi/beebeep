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

#ifndef MM_BACKUPRESTORECONTROLLER_H
#define MM_BACKUPRESTORECONTROLLER_H

#include "BackupRestoreResult.h"

#include <QObject>
#include <QString>

class CoreClient;

/**
 * @class BackupRestoreController
 * @brief The restore's words in the window (context property `backupRestoreController`): the restore screen's password and answer, and what a start says about a restore.
 *
 * **The restore screen** shows while a sealed backup waits for its password
 * (databaseOpenFailure "restorePending"): restore() hands the password to
 * Core by move; a wrong one says so (canTry stays), a damaged or newer file
 * or too little space says why and leaves only Cancel; a restore that ended
 * -- made, or failed and put back -- and Cancel both ask to start BeeBEEP
 * again (relaunchRequested()), without the restore's options.
 *
 * **The start notice** (startNotice) says once why a restore asked at this
 * start restored nothing, or that the one before was put back: the
 * unexpected error's words, since the data is as it was. At the first start
 * after a restore that was made it says once, when some rule on how long the
 * messages are kept is not "Never", that they go again from the next day.
 */
class BackupRestoreController : public QObject
{
  Q_OBJECT
  Q_PROPERTY( bool busy READ isBusy NOTIFY stateChanged )
  Q_PROPERTY( bool canTry READ canTry NOTIFY stateChanged )
  Q_PROPERTY( QString sentence READ sentence NOTIFY stateChanged )
  Q_PROPERTY( QString startNotice READ startNotice NOTIFY startNoticeChanged )

public:
  explicit BackupRestoreController( CoreClient& core_client, QObject* parent = nullptr );

  /** @return True while Core restores with the password given. */
  [[nodiscard]] inline bool isBusy() const noexcept { return m_busy; }
  /** @return False once the file was refused for good: only Cancel is left. */
  [[nodiscard]] inline bool canTry() const noexcept { return m_canTry; }
  /** @return The screen's sentence under the password: why the last try restored nothing; empty before. */
  [[nodiscard]] inline const QString& sentence() const noexcept { return m_sentence; }
  /** @return What this start says about a restore, once; empty when nothing. */
  [[nodiscard]] inline const QString& startNotice() const noexcept { return m_startNotice; }

  /**
   * @brief What the start knew about a restore (CoreBootstrap): the start notice.
   * @param result Why a restore asked at this start restored nothing; Done when none was asked or it relaunched.
   * @param needed_bytes For NotEnoughSpace.
   * @param undone This start put back a restore that failed or did not finish.
   */
  void setStartOutcome( BackupRestoreResult result, qint64 needed_bytes, bool undone );

  /** @brief The screen's Restore: the password handed on by move; QML's own copy is the field's, which the screen clears. */
  Q_INVOKABLE void restore( const QString& password );
  /** @brief The screen's Cancel: BeeBEEP starts again with nothing restored. */
  Q_INVOKABLE void cancel();
  /** @brief The start notice was read. */
  Q_INVOKABLE void dismissStartNotice();

  /** @return The sentence a refusal is said with; empty for Done. */
  [[nodiscard]] static QString sentenceFor( BackupRestoreResult result, qint64 needed_bytes );

signals:
  void stateChanged();
  void startNoticeChanged();
  /** @brief Start BeeBEEP again, without the restore's options: the restore ended, or the person cancelled it. */
  void relaunchRequested();

private:
  /** @return The first start's sentence after a restore, the person's rules or the administrator's; empty when none deletes. */
  [[nodiscard]] QString heldMessagesSentence() const;
  void onAnswer( BackupRestoreResult result, qint64 needed_bytes );

  CoreClient& m_coreClient;
  bool m_busy = false;
  bool m_canTry = true;
  QString m_sentence;
  QString m_startNotice;
};

#endif // MM_BACKUPRESTORECONTROLLER_H
