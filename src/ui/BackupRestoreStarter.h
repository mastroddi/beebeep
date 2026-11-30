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


#ifndef MM_BACKUPRESTORESTARTER_H
#define MM_BACKUPRESTORESTARTER_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>

class BackupController;
class CoreClient;

/**
 * @class BackupRestoreStarter
 * @brief "Restore from a backup file..." in a running window (context property `backupRestoreStarter`): the file picked, its header checked, then BeeBEEP started again to restore it.
 *
 * **Every entry point only picks and asks**: pick() reads the file's header
 * and nothing more -- a damaged file or one a newer BeeBEEP made is said at
 * once (refusal), nothing started -- and confirm() asks main() to start
 * BeeBEEP again with the restore's options (relaunchRequested()). The file
 * is read whole only by that start, before any database opens: the window
 * never restores in place.
 *
 * **Deliberately its own class, not BackupRestoreController's**: that one
 * holds the restore screen of a start already restoring; this one a choice
 * made while BeeBEEP runs, on the Shell, the welcome or the recovery screen.
 *
 * **Never while a backup is being made**: confirm() refuses while
 * BackupController's export runs, since the start again would end it half
 * written.
 */
class BackupRestoreStarter : public QObject
{
  Q_OBJECT
  Q_PROPERTY( QString fileName READ fileName NOTIFY stateChanged )
  Q_PROPERTY( QString refusal READ refusal NOTIFY stateChanged )
  Q_PROPERTY( bool canConfirm READ canConfirm NOTIFY stateChanged )

public:
  BackupRestoreStarter( CoreClient& core_client, const BackupController& backup_controller, QObject* parent = nullptr );

  /** @return The picked file's name, for the confirmation; empty before a file passed pick(). */
  [[nodiscard]] QString fileName() const;
  /** @return Why the picked file cannot be restored, said at once; empty when it can. */
  [[nodiscard]] inline const QString& refusal() const noexcept { return m_refusal; }
  /** @return True when confirm() would start BeeBEEP again: a file picked, and no backup being made. */
  [[nodiscard]] bool canConfirm() const noexcept;

  /**
   * @brief The person picked file_url: its header read, nothing else.
   * @return True when it reads as a backup this build can restore: the confirmation comes next. False: refusal() says why.
   *
   * Only a local file is taken, by its absolute path; anything else is said as a damaged file.
   */
  Q_INVOKABLE bool pick( const QUrl& file_url );

  /**
   * @brief The person confirmed: relaunchRequested() with the restore's options for the picked file.
   *
   * Nothing unless canConfirm(). From
   * the screen that says this computer lacks the key of its data, the
   * options carry "Start with new keys" too: no store is open to restore into.
   */
  Q_INVOKABLE void confirm();

signals:
  void stateChanged();
  /**
   * @brief Start BeeBEEP again with options after the arguments any start again keeps.
   * @param options CommandLineOptions::restoreAnswers(): the file and, from the missing key, the new keys.
   */
  void relaunchRequested( const QStringList& options );

private:
  void setPicked( const QString& file_path, const QString& refusal );

  CoreClient& m_coreClient;
  const BackupController& m_backupController;
  QString m_filePath;
  QString m_refusal;
};

#endif // MM_BACKUPRESTORESTARTER_H
