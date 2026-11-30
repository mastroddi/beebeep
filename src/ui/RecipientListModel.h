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

#ifndef MM_RECIPIENTLISTMODEL_H
#define MM_RECIPIENTLISTMODEL_H

#include "RecipientRow.h"

#include <QAbstractListModel>
#include <QList>
#include <QStringList>

class ChatListModel;
class UserListModel;

/**
 * @class RecipientListModel
 * @brief Who a message can go to, as one list (context property `recipientListModel`): the chats, then the people with no chat yet.
 *
 * The chats as the Chats tab orders them, the archived ones only when a search
 * finds them; then the people with no chat yet, online first, then by name. A
 * person appears once. The room of whoever is online, the local user and a
 * blocked person with no chat are left out.
 *
 * **Deliberately one flat list built in C++, not a QML merge of two**: one row
 * order, one search, one thing to test. It follows ChatListModel and
 * UserListModel, and it chooses only: the sending stays the caller's.
 */
class RecipientListModel : public QAbstractListModel
{
  Q_OBJECT
  Q_PROPERTY( QString searchText READ searchText WRITE setSearchText NOTIFY searchTextChanged )
  Q_PROPERTY( QStringList allowedKinds READ allowedKinds WRITE setAllowedKinds NOTIFY allowedKindsChanged )

public:
  enum Role
  {
    KindRole = Qt::UserRole + 1,
    ChatIdRole,
    TitleRole,
    ColorHexRole,
    AvatarVersionRole,
    IsOnlineRole,
    SectionRole
  };

  /**
   * @param chats The chats; it must outlive this model.
   * @param users The people; it must outlive this model.
   * @param parent Optional QObject parent.
   */
  RecipientListModel( const ChatListModel& chats, const UserListModel& users, QObject* parent = nullptr );

  [[nodiscard]] int rowCount( const QModelIndex& parent = QModelIndex() ) const override;
  [[nodiscard]] QVariant data( const QModelIndex& index, int role = Qt::DisplayRole ) const override;
  [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

  /** @brief What the search field holds: part of a title, whatever its case. */
  [[nodiscard]] QString searchText() const;
  void setSearchText( const QString& search_text );

  /** @brief The kinds a caller allows, of "chat", "group" and "contact"; all three by default. */
  [[nodiscard]] QStringList allowedKinds() const;
  void setAllowedKinds( const QStringList& allowed_kinds );

signals:
  void searchTextChanged();
  void allowedKindsChanged();

private:
  /** Every source's change passes here; the list is replaced only if a row differs, so a change nobody sees scrolls nothing. */
  void rebuild();
  [[nodiscard]] QList<RecipientRow> computeRows() const;
  void follow( const QAbstractItemModel& source );

  const ChatListModel& m_chats;
  const UserListModel& m_users;
  QString m_searchText;
  QStringList m_allowedKinds;
  QList<RecipientRow> m_rows;
};

#endif // MM_RECIPIENTLISTMODEL_H
