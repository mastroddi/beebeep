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


#ifndef MM_DATAFOLDERPRIVACYNOTICE_H
#define MM_DATAFOLDERPRIVACYNOTICE_H

#include <QObject>
#include <QString>

class CoreClient;
class QSettings;

/**
 * @class DataFolderPrivacyNotice
 * @brief Whether the notice "This folder cannot be made private", or a portable copy's "keeps its key with its data", is due: once per folder, until the person closes it.
 *
 * Core says at every start whether the data folder could be made its
 * owner's alone (CoreStateApp::isDataFolderNotPrivate()); the log, the
 * console's status and the support file say it every time. The notice on
 * top says it **once per folder**: closing it records the folder
 * (`DataFolder/NotPrivateNoticeClosedFor`, its path), and a later start
 * that finds the same folder still not private says nothing on top.
 * Another folder is said again; so is the same one after a start that
 * found it private, which forgets the record.
 *
 * **A portable copy's key, one notice and not two**: when this run's
 * master secret is kept in the folder's own settings file
 * (CoreStateApp::isMasterKeptWithData()), whoever copies the folder reads
 * everything, private or not -- so the notice is due either way, says that
 * instead (keyKeptWithData), and keeps the same once-per-folder record.
 *
 * **Deliberately recorded by the close, never by the showing**: a notice
 * nobody saw (a headless run, a window closed at once) is not said.
 */
class DataFolderPrivacyNotice : public QObject
{
  Q_OBJECT
  /** @brief The notice is to be shown: until close(). */
  Q_PROPERTY( bool due READ isDue NOTIFY dueChanged )
  /** @brief The folder judged, with the system's separators: what the notice names. */
  Q_PROPERTY( QString folder READ folder CONSTANT )
  /** @brief The notice is the portable copy's: its key is kept with its data (CoreStateApp::isMasterKeptWithData()), whatever the folder's privacy. */
  Q_PROPERTY( bool keyKeptWithData READ isKeyKeptWithData NOTIFY dueChanged )

public:
  /**
   * @param client The door to Core's state; must outlive this object.
   * @param settings The settings file in the data folder, where the closed folder is kept; its folder is the one judged. Must outlive this object.
   * @param parent Optional QObject parent.
   */
  DataFolderPrivacyNotice( CoreClient& client, QSettings& settings, QObject* parent = nullptr );

  [[nodiscard]] bool isDue() const noexcept { return m_due; }
  [[nodiscard]] bool isKeyKeptWithData() const noexcept { return m_keyKeptWithData; }
  [[nodiscard]] QString folder() const;

  /** @brief The person closed the notice: this folder is not said again while it stays not private. */
  Q_INVOKABLE void close();

signals:
  void dueChanged();

private:
  /** @brief Reads Core's answer; a private folder forgets the record. */
  void refresh();

  CoreClient& m_client;
  QSettings& m_settings;
  QString m_folder; /**< The data folder: the settings file's. */
  bool m_due{ false };
  bool m_keyKeptWithData{ false };
};

#endif // MM_DATAFOLDERPRIVACYNOTICE_H
