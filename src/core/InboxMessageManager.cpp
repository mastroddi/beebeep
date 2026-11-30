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

#include "InboxMessageManager.h"

void InboxMessageManager::trackPending( const ChatMessage& message )
{
  m_pending.insert( message.messageUuid(), message );
}

ChatMessage InboxMessageManager::take( const QUuid& message_uuid )
{
  return m_pending.take( message_uuid ); // default-constructed ChatMessage if message_uuid isn't a key
}

bool InboxMessageManager::contains( const QUuid& message_uuid ) const
{
  return m_pending.contains( message_uuid );
}

ChatMessage InboxMessageManager::pending( const QUuid& message_uuid ) const
{
  return m_pending.value( message_uuid );
}

bool InboxMessageManager::isEmpty() const noexcept
{
  return m_pending.isEmpty();
}
