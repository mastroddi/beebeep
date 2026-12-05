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

#ifndef MM_CHATARCHIVELISTMODEL_H
#define MM_CHATARCHIVELISTMODEL_H

#include "ChatArchive.h"
#include "CoreTypes.h"

#include <QAbstractListModel>
#include <QList>
#include <QVariantMap>

class CoreClient;

/**
 * @class ChatArchiveListModel
 * @brief The chat archives for QML: the Archive list, the Archive row's count, and the card a linked chat shows.
 *
 * Reads the list Core's side publishes (CoreStateApp::chatArchives()), the
 * most recent last entry first, then by title and id. **The
 * linked chat is resolved here, at display time**, from the uuid an
 * archive keeps to the chat's local VNumber: a private chat is its user's,
 * a group's chat its group's, by ChatArchiveLinkedChat's rule over the
 * published users. A user or group not known (any more) leaves
 * the archive unlinked on screen, and it stays in the Archive list.
 */
class ChatArchiveListModel : public QAbstractListModel
{
  Q_OBJECT
  Q_PROPERTY( int count READ count NOTIFY countChanged )
  /** @brief Moves on at every change of the list or of a link, so a binding on archiveForChat() reads it again. */
  Q_PROPERTY( int revision READ revision NOTIFY revisionChanged )
public:
  enum Roles
  {
    ArchiveIdRole = Qt::UserRole + 1,
    TitleRole,
    EntryCountRole,
    FirstAtRole,
    LastAtRole,
    LinkKindRole,
    LinkedChatIdRole
  };

  explicit ChatArchiveListModel( CoreClient& core_client, QObject* parent = nullptr );

  [[nodiscard]] int rowCount( const QModelIndex& parent = QModelIndex() ) const override;
  [[nodiscard]] QVariant data( const QModelIndex& index, int role = Qt::DisplayRole ) const override;
  [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

  [[nodiscard]] inline int count() const noexcept { return static_cast<int>( m_archives.size() ); }
  [[nodiscard]] inline int revision() const noexcept { return m_revision; }

  /**
   * @return The archive linked to chat_id (archiveId, title, entryCount, firstAt, lastAt); empty when none is.
   *
   * Two chats joined may each have had one: the one with the most recent last entry is the chat's, the other is
   * still in the Archive list.
   */
  [[nodiscard]] Q_INVOKABLE QVariantMap archiveForChat( VNumber chat_id ) const;

  /** @return One archive by its id, as archiveForChat() gives it; empty when there is none. */
  [[nodiscard]] Q_INVOKABLE QVariantMap archiveAsMap( const QString& archive_id ) const;

  /** @return The id of the most recent archive titled title; empty when there is none. */
  [[nodiscard]] Q_INVOKABLE QString archiveIdOf( const QString& title ) const;

  /** @brief Deletes one archive for good; the list follows once it is gone. */
  Q_INVOKABLE void remove( const QString& archive_id );

signals:
  void countChanged();
  void revisionChanged();

private:
  void reload();
  void refreshLinks();
  [[nodiscard]] VNumber linkedChatIdOf( const ChatArchive& archive ) const;
  [[nodiscard]] QString titleOf( const ChatArchive& archive ) const;
  [[nodiscard]] QVariantMap toMap( int row ) const;

  CoreClient& m_coreClient;
  QList<ChatArchive> m_archives;
  QList<VNumber> m_linkedChatIds; ///< Beside m_archives, row for row.
  int m_revision = 0;
};

#endif // MM_CHATARCHIVELISTMODEL_H
