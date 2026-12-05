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

#ifndef MM_CHATARCHIVESERVICE_H
#define MM_CHATARCHIVESERVICE_H

#include "ChatArchive.h"
#include "ChatArchiveContent.h"
#include "ChatArchiveImportItem.h"
#include "ChatArchiveImportResult.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QObject>
#include <QUuid>

class DatabaseTaskRunner;

/**
 * @class ChatArchiveService
 * @brief The chat archives of this installation, on the main thread: their list, and the round trips that load, delete and store them in `beecache.db`.
 *
 * Every operation runs on the database thread through
 * DatabaseTaskRunner::executeCacheTask() and answers with a signal on the
 * main thread, as every other database round trip does; the list is kept
 * here, refreshed after each change, and published with Core's state.
 *
 * **Not part of Core**: an archive has no peer, no message and no network
 * behind it, and nothing in Core needs one. ServiceHost owns this service,
 * hands it the task runner while the database thread runs; the console
 * reaches it through ServiceHost, the interface through CorePublisher, on
 * Core's side.
 */
class ChatArchiveService : public QObject
{
  Q_OBJECT
public:
  explicit ChatArchiveService( QObject* parent = nullptr );

  /**
   * @brief The database thread's runner while it runs; null once it stops.
   *
   * ServiceHost sets it when it starts the database thread and clears it
   * before stopping it, so a request after a stop is simply refused.
   */
  void setTaskRunner( DatabaseTaskRunner* task_runner ) noexcept;
  [[nodiscard]] inline bool isAvailable() const noexcept { return mp_taskRunner != nullptr; }

  /**
   * @brief True once the list was read from the open database, false again when the runner goes.
   *
   * Before it, archives() is empty because nothing was read yet, not because
   * there is no archive: whoever must tell the two apart (the console) asks.
   */
  [[nodiscard]] inline bool isLoaded() const noexcept { return m_loaded; }

  /** @return The archives as last loaded, the most recent last entry first, then by title and id. */
  [[nodiscard]] inline const QList<ChatArchive>& archives() const noexcept { return m_archives; }

  /** @return The archive with this id; an invalid one when there is none. */
  [[nodiscard]] ChatArchive archive( const QUuid& archive_id ) const;

  /** @brief Reloads the list; archivesChanged() follows. */
  void refresh();

  /** @brief Loads one archive's content and its thumbnails; contentLoaded() follows. */
  void loadContent( const QUuid& archive_id );

  /**
   * @brief Deletes one archive and the media only it showed; archivesChanged() then removed() follow.
   *
   * **Deliberately the list first**: the new list comes back with the
   * delete, in the same round trip, so whoever hears removed() already
   * reads a list without the archive.
   */
  void remove( const QUuid& archive_id );

  /**
   * @brief Stores what an import read, each archive all or nothing; archivesChanged() then importFinished() follow.
   *
   * The list comes back with the store, as with remove(), so whoever hears
   * importFinished() already reads the archives it counts.
   * @param items The archives read, each stored all or nothing; media they carry is stored with them.
   * @param result What the reading already counted (the file, the chats read, the media); the store adds what it did.
   */
  void store( const QList<ChatArchiveImportItem>& items, const ChatArchiveImportResult& result );

  /**
   * @brief Moves the archives linked to one user over to another, as a private chat joins another; archivesChanged() follows when one moved.
   * @param from_user_uuid The user whose private chat joined another.
   * @param to_user_uuid The user whose private chat it joined.
   */
  void relinkUser( const QUuid& from_user_uuid, const QUuid& to_user_uuid );

  /** @brief Reports an import that stored nothing (the file refused, or not there): importFinished() at once. */
  void reportImport( const ChatArchiveImportResult& result );

signals:
  void archivesChanged();
  void contentLoaded( const QUuid& archive_id, const ChatArchiveContent& content, const QHash<QByteArray, QByteArray>& thumbnails, bool ok );
  void removed( const QUuid& archive_id, bool ok );
  void importFinished( const ChatArchiveImportResult& result );

private:
  void onListLoaded( const QList<ChatArchive>& archives );
  void onRemoved( const QUuid& archive_id, bool ok, const QList<ChatArchive>& archives );
  void onStored( const ChatArchiveImportResult& result, const QList<ChatArchive>& archives );

  DatabaseTaskRunner* mp_taskRunner = nullptr;
  QList<ChatArchive> m_archives;
  bool m_loaded = false;
};

#endif // MM_CHATARCHIVESERVICE_H
