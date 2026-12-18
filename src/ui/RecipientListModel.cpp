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

#include "RecipientListModel.h"

#include "ChatListModel.h"
#include "UserListModel.h"

#include <QHash>
#include <QSet>
#include <algorithm>

namespace
{
const QString c_kindChat = QStringLiteral( "chat" );
const QString c_kindGroup = QStringLiteral( "group" );
const QString c_kindContact = QStringLiteral( "contact" );
const QString c_sectionChats = QStringLiteral( "chats" );
const QString c_sectionContacts = QStringLiteral( "contacts" );
}

RecipientListModel::RecipientListModel( const ChatListModel& chats, const UserListModel& users, QObject* parent )
 : QAbstractListModel( parent ),
   m_chats( chats ),
   m_users( users ),
   m_allowedKinds( { c_kindChat, c_kindGroup, c_kindContact } )
{
  setObjectName( QStringLiteral( "RecipientListModel" ) );
  follow( chats );
  follow( users );
  m_rows = computeRows();
}

void RecipientListModel::follow( const QAbstractItemModel& source )
{
  connect( &source, &QAbstractItemModel::rowsInserted, this, &RecipientListModel::rebuild );
  connect( &source, &QAbstractItemModel::rowsRemoved, this, &RecipientListModel::rebuild );
  connect( &source, &QAbstractItemModel::rowsMoved, this, &RecipientListModel::rebuild );
  connect( &source, &QAbstractItemModel::modelReset, this, &RecipientListModel::rebuild );
  connect( &source, &QAbstractItemModel::dataChanged, this, &RecipientListModel::rebuild );
}

int RecipientListModel::rowCount( const QModelIndex& parent ) const
{
  return parent.isValid() ? 0 : static_cast<int>( m_rows.size() );
}

QVariant RecipientListModel::data( const QModelIndex& index, int role ) const
{
  if( !index.isValid() || index.row() < 0 || index.row() >= m_rows.size() )
    return QVariant();
  const RecipientRow& row = m_rows.at( index.row() );
  switch( role )
  {
  case KindRole:
    return row.kind;
  case ChatIdRole:
    return QVariant::fromValue( row.chatId );
  case TitleRole:
    return row.title;
  case ColorHexRole:
    return row.colorHex;
  case AvatarVersionRole:
    return row.avatarVersion;
  case IsOnlineRole:
    return row.online;
  case SectionRole:
    return row.section;
  default:
    return QVariant();
  }
}

QHash<int, QByteArray> RecipientListModel::roleNames() const
{
  return { { KindRole, "kind" },
           { ChatIdRole, "chatId" },
           { TitleRole, "title" },
           { ColorHexRole, "colorHex" },
           { AvatarVersionRole, "avatarVersion" },
           { IsOnlineRole, "online" },
           { SectionRole, "section" } };
}

QString RecipientListModel::searchText() const
{
  return m_searchText;
}

void RecipientListModel::setSearchText( const QString& search_text )
{
  if( m_searchText == search_text )
    return;
  m_searchText = search_text;
  emit searchTextChanged();
  rebuild();
}

QStringList RecipientListModel::allowedKinds() const
{
  return m_allowedKinds;
}

void RecipientListModel::setAllowedKinds( const QStringList& allowed_kinds )
{
  if( m_allowedKinds == allowed_kinds )
    return;
  m_allowedKinds = allowed_kinds;
  emit allowedKindsChanged();
  rebuild();
}

void RecipientListModel::rebuild()
{
  QList<RecipientRow> rows = computeRows();
  if( rows == m_rows )
    return;
  beginResetModel();
  m_rows = std::move( rows );
  endResetModel();
}

QList<RecipientRow> RecipientListModel::computeRows() const
{
  const QString searched = m_searchText.trimmed();
  const auto is_shown = [ this, &searched ]( const RecipientRow& row )
  {
    return m_allowedKinds.contains( row.kind ) && ( searched.isEmpty() || row.title.contains( searched, Qt::CaseInsensitive ) );
  };

  QHash<VNumber, bool> online_of;
  for( int row = 0; row < m_users.rowCount(); ++row )
  {
    const QModelIndex user = m_users.index( row );
    online_of.insert( m_users.data( user, UserListModel::UserIdRole ).value<VNumber>(), m_users.data( user, UserListModel::IsOnlineRole ).toBool() );
  }

  QList<RecipientRow> rows;
  QSet<VNumber> with_a_chat;
  for( int row = 0; row < m_chats.rowCount(); ++row )
  {
    const QModelIndex chat = m_chats.index( row );
    if( m_chats.data( chat, ChatListModel::IsDefaultChatRole ).toBool() )
      continue;
    const VNumber chat_id = m_chats.data( chat, ChatListModel::ChatIdRole ).value<VNumber>();
    with_a_chat.insert( chat_id ); // an archived chat too: that person is in Chats, found by a search, never twice
    if( m_chats.data( chat, ChatListModel::IsArchivedRole ).toBool() && searched.isEmpty() )
      continue;
    const bool is_group = m_chats.data( chat, ChatListModel::IsGroupRole ).toBool();
    const RecipientRow recipient { is_group ? c_kindGroup : c_kindChat,
                                   chat_id,
                                   m_chats.data( chat, ChatListModel::TitleRole ).toString(),
                                   m_chats.data( chat, ChatListModel::ColorHexRole ).toString(),
                                   m_chats.data( chat, ChatListModel::AvatarVersionRole ).toLongLong(),
                                   !is_group && online_of.value( chat_id, false ),
                                   c_sectionChats };
    if( is_shown( recipient ) )
      rows.append( recipient );
  }

  QList<RecipientRow> contacts;
  for( int row = 0; row < m_users.rowCount(); ++row )
  {
    const QModelIndex user = m_users.index( row );
    const VNumber user_id = m_users.data( user, UserListModel::UserIdRole ).value<VNumber>();
    if( with_a_chat.contains( user_id ) || m_users.data( user, UserListModel::IsBlockedRole ).toBool() )
      continue;
    const RecipientRow recipient { c_kindContact,
                                   user_id,
                                   m_users.data( user, UserListModel::DisplayNameRole ).toString(),
                                   m_users.data( user, UserListModel::ColorHexRole ).toString(),
                                   m_users.data( user, UserListModel::AvatarVersionRole ).toLongLong(),
                                   m_users.data( user, UserListModel::IsOnlineRole ).toBool(),
                                   c_sectionContacts,
                                   m_users.data( user, UserListModel::HasOwnNameRole ).toBool() };
    if( is_shown( recipient ) )
      contacts.append( recipient );
  }
  std::ranges::sort( contacts, []( const RecipientRow& left, const RecipientRow& right )
  {
    if( left.ownName != right.ownName )
      return left.ownName; // "Bee-123456" after every named contact, as in Users
    if( left.online != right.online )
      return left.online;
    const int by_name = left.title.localeAwareCompare( right.title );
    return by_name != 0 ? by_name < 0 : left.chatId < right.chatId;
  } );
  rows.append( contacts );
  return rows;
}
