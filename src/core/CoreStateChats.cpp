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


#include "CoreStateChats.h"
#include "ChatArchiveRules.h"
#include "Core.h"
#include "CoreStateUsers.h"


namespace
{

/** ChatLastReaction has no equality of its own: every field. */
bool sameReactions( const QHash<VNumber, ChatLastReaction>& a, const QHash<VNumber, ChatLastReaction>& b )
{
  if( a.size() != b.size() )
    return false;
  for( auto it = a.cbegin(); it != a.cend(); ++it )
  {
    const auto other = b.constFind( it.key() );
    if( other == b.cend() )
      return false;
    const ChatLastReaction& x = it.value();
    const ChatLastReaction& y = other.value();
    if( x.messageUuid != y.messageUuid || x.messageSenderId != y.messageSenderId || x.reactorId != y.reactorId || x.emoji != y.emoji || x.timestamp != y.timestamp )
      return false;
  }
  return true;
}

/** ChatMessage's equality is its uuid's: a last message edited or deleted in place differs by these. */
bool sameMessages( const QHash<VNumber, ChatMessage>& a, const QHash<VNumber, ChatMessage>& b )
{
  if( a.size() != b.size() )
    return false;
  for( auto it = a.cbegin(); it != a.cend(); ++it )
  {
    const auto other = b.constFind( it.key() );
    if( other == b.cend() )
      return false;
    const ChatMessage& x = it.value();
    const ChatMessage& y = other.value();
    if( x.messageUuid() != y.messageUuid() || x.text() != y.text() || x.editedAt() != y.editedAt() || x.deletedAt() != y.deletedAt() )
      return false;
  }
  return true;
}

} // anonymous namespace

CoreStateChats CoreStateChats::fromCore( const Core& core )
{
  CoreStateChats chats;
  chats.m_lastMessages = core.lastMessages();
  chats.m_lastReactions = core.lastReactions();
  chats.m_unreadCounts = core.unreadCounts();
  chats.m_unreadMentionCounts = core.unreadMentionCounts();
  chats.m_unreadCountsAtLoad = core.unreadCountsAtLoad();
  chats.m_unreadMentionCountsAtLoad = core.unreadMentionCountsAtLoad();
  chats.m_chatIdsWithMessages = core.chatIdsWithMessages();
  chats.m_mutedChatIds = core.mutedChatIdSet();
  chats.m_keepMessagesRule = core.keepMessagesRule();
  chats.m_chatKeepMessagesRules = core.chatKeepMessagesRules();
  chats.m_keepMessagesLocked = core.isKeepMessagesLocked();
  chats.m_keepMessagesHoldBegan = core.keepMessagesHoldBegan();
  chats.m_archivedChatIds = core.archivedChatIdSet();
  chats.m_chatDrafts = core.chatDrafts();
  chats.m_pinnedMessageUuids = core.pinnedMessageUuids();
  chats.m_waitingMessages = core.waitingMessagesByChat();
  chats.m_chatActivities = core.chatActivities();
  chats.m_typingUsers = core.typingUsersByChat();
  chats.m_systemLines = core.systemLinesByChat();
  chats.m_groupAcceptances = core.groupAcceptancesByUuid();
  chats.m_messageChangeConfig = core.messageChangeConfig();
  chats.m_copiesLeftBeforeStart = core.copiesLeftBeforeStart();
  return chats;
}

VNumberSet CoreStateChats::copiesLeftBeforeStart( const QUuid& message_uuid ) const
{
  return m_copiesLeftBeforeStart.value( message_uuid );
}

bool CoreStateChats::isChatMuted( VNumber chat_id ) const
{
  return m_mutedChatIds.contains( chat_id );
}

bool CoreStateChats::isChatArchivedByHand( VNumber chat_id ) const
{
  return m_archivedChatIds.contains( chat_id );
}

bool CoreStateChats::isChatArchived( VNumber chat_id, const CoreStateUsers& users ) const
{
  return ChatArchiveRules::isArchived( isChatArchivedByHand( chat_id ), chat_id, users.findUser( chat_id ) );
}

ChatDraft CoreStateChats::chatDraft( VNumber chat_id ) const
{
  return m_chatDrafts.value( chat_id );
}

QUuid CoreStateChats::pinnedMessageUuid( VNumber chat_id ) const
{
  return m_pinnedMessageUuids.value( chat_id );
}

QList<VNumber> CoreStateChats::chatsWithWaitingMessages() const
{
  return m_waitingMessages.keys();
}

int CoreStateChats::waitingMessageCount( VNumber chat_id ) const
{
  return m_waitingMessages.value( chat_id ).first;
}

QList<VNumber> CoreStateChats::currentlyTypingUsersInChat( VNumber chat_id ) const
{
  return m_typingUsers.value( chat_id );
}

ChatActivity CoreStateChats::chatActivityOf( VNumber chat_id, VNumber sender_id ) const
{
  return m_chatActivities.value( chat_id ).value( sender_id, ChatActivity::Idle );
}

QList<ChatMessage> CoreStateChats::systemLines( VNumber chat_id ) const
{
  return m_systemLines.value( chat_id );
}

GroupAcceptance CoreStateChats::groupAcceptance( const QUuid& group_uuid ) const
{
  return m_groupAcceptances.value( group_uuid );
}

QStringList CoreStateChats::differences( const CoreStateChats& whole ) const
{
  QStringList differences;
  const auto note = [ &differences ]( bool differs, const char* container )
  {
    if( differs )
      differences.append( QLatin1String( container ) );
  };
  note( !sameMessages( m_lastMessages, whole.m_lastMessages ), "lastMessages" );
  note( !sameReactions( m_lastReactions, whole.m_lastReactions ), "lastReactions" );
  note( m_unreadCounts != whole.m_unreadCounts, "unreadCounts" );
  note( m_unreadMentionCounts != whole.m_unreadMentionCounts, "unreadMentionCounts" );
  note( m_unreadCountsAtLoad != whole.m_unreadCountsAtLoad, "unreadCountsAtLoad" );
  note( m_unreadMentionCountsAtLoad != whole.m_unreadMentionCountsAtLoad, "unreadMentionCountsAtLoad" );
  note( m_chatIdsWithMessages != whole.m_chatIdsWithMessages, "chatIdsWithMessages" );
  note( m_mutedChatIds != whole.m_mutedChatIds, "mutedChatIds" );
  note( m_keepMessagesRule != whole.m_keepMessagesRule, "keepMessagesRule" );
  note( m_chatKeepMessagesRules != whole.m_chatKeepMessagesRules, "chatKeepMessagesRules" );
  note( m_keepMessagesLocked != whole.m_keepMessagesLocked, "keepMessagesLocked" );
  note( m_keepMessagesHoldBegan != whole.m_keepMessagesHoldBegan, "keepMessagesHoldBegan" );
  note( m_archivedChatIds != whole.m_archivedChatIds, "archivedChatIds" );
  note( m_chatDrafts != whole.m_chatDrafts, "chatDrafts" );
  note( m_pinnedMessageUuids != whole.m_pinnedMessageUuids, "pinnedMessageUuids" );
  note( m_waitingMessages != whole.m_waitingMessages, "waitingMessages" );
  note( m_chatActivities != whole.m_chatActivities, "chatActivities" );
  note( m_typingUsers != whole.m_typingUsers, "typingUsers" );
  note( m_systemLines != whole.m_systemLines, "systemLines" );
  note( m_groupAcceptances != whole.m_groupAcceptances, "groupAcceptances" );
  note( m_messageChangeConfig.messageEditWindowSecs != whole.m_messageChangeConfig.messageEditWindowSecs
        || m_messageChangeConfig.messageDeleteWindowSecs != whole.m_messageChangeConfig.messageDeleteWindowSecs, "messageChangeConfig" );
  note( m_copiesLeftBeforeStart != whole.m_copiesLeftBeforeStart, "copiesLeftBeforeStart" );
  return differences;
}
