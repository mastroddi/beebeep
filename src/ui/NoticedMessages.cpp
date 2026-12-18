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

#include "NoticedMessages.h"

#include <algorithm>

void NoticedMessages::note( VNumber chat_id, const QUuid& message_uuid, int how_many )
{
  Waiting waiting{ chat_id, message_uuid, std::max( how_many, 1 ) };
  const auto it = std::ranges::find( m_chats, chat_id, &Waiting::chatId );
  if( it != m_chats.end() )
  {
    waiting.count += it->count;
    m_chats.erase( it );
  }
  m_chats.append( waiting );
}

bool NoticedMessages::limitTo( VNumber chat_id, int unread_count )
{
  const auto it = std::ranges::find( m_chats, chat_id, &Waiting::chatId );
  if( it == m_chats.end() || it->count <= unread_count )
    return false;
  if( unread_count > 0 )
    it->count = unread_count;
  else
    m_chats.erase( it );
  return true;
}

void NoticedMessages::withdraw( const QUuid& message_uuid )
{
  const auto it = std::ranges::find( m_chats, message_uuid, &Waiting::newestUuid );
  if( it != m_chats.end() )
    it->newestUuid = QUuid();
}

int NoticedMessages::count() const noexcept
{
  int total = 0;
  for( const Waiting& waiting : m_chats )
    total += waiting.count;
  return total;
}

VNumber NoticedMessages::newestChatId() const noexcept
{
  return m_chats.isEmpty() ? ID_INVALID : m_chats.last().chatId;
}

QUuid NoticedMessages::newestMessageUuid() const
{
  return m_chats.isEmpty() ? QUuid() : m_chats.last().newestUuid;
}
