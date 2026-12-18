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

#ifndef MM_CORESTATECHATS_H
#define MM_CORESTATECHATS_H

#include "ChatActivity.h"
#include "ChatDraft.h"
#include "ChatLastReaction.h"
#include "ChatMessage.h"
#include "CoreTypes.h"
#include "GroupAcceptance.h"
#include "MessageChangeConfig.h"
#include "MessageRetention.h"
#include "VNumberSet.h"

#include <QHash>
#include <QList>
#include <QSet>
#include <QStringList>
#include <QUuid>

#include <utility>

class Core;
class CoreStateUsers;

/**
 * @class CoreStateChats
 * @brief What the chat list and a conversation read of Core per chat: the last message and reaction, the unread counts, muted, archived, how long the messages are kept, the draft, the pinned message, what waits, who is typing, the system lines, the accepted invitations.
 *
 * One domain of CoreState. The getters keep Core's own names, so the
 * interface reads it as it read Core.
 *
 * **Deliberately copies of Core's containers, rebuilt whole**: each is
 * implicitly shared, so a rebuild is a dozen reference counts and Core's
 * next write to a container pays one copy of it, on Core's thread. Nothing
 * here is computed per chat, so a rebuild in part would save nothing.
 *
 * **Deliberately no message of a chat beyond its last one**: a
 * conversation keeps its own window of messages, fed by Core's signals,
 * which carry them by value.
 */
class CoreStateChats
{
public:
  CoreStateChats() = default;

  /** @brief The domain as Core holds it now. Called on Core's thread, by CorePublisher alone. */
  [[nodiscard]] static CoreStateChats fromCore( const Core& core );

  /** @brief Core::lastMessages(). */
  [[nodiscard]] inline const QHash<VNumber, ChatMessage>& lastMessages() const noexcept;

  /** @brief Core::lastReactions(). */
  [[nodiscard]] inline const QHash<VNumber, ChatLastReaction>& lastReactions() const noexcept;

  /** @brief Core::unreadCounts(). */
  [[nodiscard]] inline const QHash<VNumber, int>& unreadCounts() const noexcept;

  /** @brief Core::unreadMentionCounts(). */
  [[nodiscard]] inline const QHash<VNumber, int>& unreadMentionCounts() const noexcept;

  /** @brief Core::unreadCountsAtLoad(). */
  [[nodiscard]] inline const QHash<VNumber, int>& unreadCountsAtLoad() const noexcept;

  /** @brief Core::unreadMentionCountsAtLoad(). */
  [[nodiscard]] inline const QHash<VNumber, int>& unreadMentionCountsAtLoad() const noexcept;

  /** @brief Core::chatIdsWithMessages(). */
  [[nodiscard]] inline const QSet<VNumber>& chatIdsWithMessages() const noexcept;

  /** @brief Core::isChatMuted(). */
  [[nodiscard]] bool isChatMuted( VNumber chat_id ) const;

  /** @brief Core::keepMessagesRule(). */
  [[nodiscard]] inline MessageRetention::Rule keepMessagesRule() const noexcept;

  /** @brief Core::isKeepMessagesLocked(). */
  [[nodiscard]] inline bool isKeepMessagesLocked() const noexcept;

  /** @brief Core::keepMessagesHoldBegan(). */
  [[nodiscard]] inline bool keepMessagesHoldBegan() const noexcept;

  /** @brief Core::chatKeepMessagesRules(): the chats with a rule of their own. */
  [[nodiscard]] inline const QHash<VNumber, MessageRetention::Rule>& chatKeepMessagesRules() const noexcept;

  /** @brief Core::isChatArchivedByHand(). */
  [[nodiscard]] bool isChatArchivedByHand( VNumber chat_id ) const;

  /**
   * @brief Core::isChatArchived(): archived by hand, or the private chat of a hidden peer.
   * @param chat_id The chat.
   * @param users The same publication's users, which know who is hidden.
   */
  [[nodiscard]] bool isChatArchived( VNumber chat_id, const CoreStateUsers& users ) const;

  /** @brief Core::chatDraft(). */
  [[nodiscard]] ChatDraft chatDraft( VNumber chat_id ) const;

  /** @brief Core::pinnedMessageUuid(). */
  [[nodiscard]] QUuid pinnedMessageUuid( VNumber chat_id ) const;

  /** @brief Core::chatsWithWaitingMessages(). */
  [[nodiscard]] QList<VNumber> chatsWithWaitingMessages() const;

  /** @brief Core::waitingMessageCount(). */
  [[nodiscard]] int waitingMessageCount( VNumber chat_id ) const;

  /** @brief Core::currentlyTypingUsersInChat(). */
  [[nodiscard]] QList<VNumber> currentlyTypingUsersInChat( VNumber chat_id ) const;

  /** @brief Core::chatActivityOf(). */
  [[nodiscard]] ChatActivity chatActivityOf( VNumber chat_id, VNumber sender_id ) const;

  /** @brief Core::systemLines(). */
  [[nodiscard]] QList<ChatMessage> systemLines( VNumber chat_id ) const;

  /** @brief Core::groupAcceptance(). */
  [[nodiscard]] GroupAcceptance groupAcceptance( const QUuid& group_uuid ) const;
  /** @brief Core::messageChangeConfig(): how long an own message may be edited and deleted for everyone. */
  [[nodiscard]] inline const MessageChangeConfig& messageChangeConfig() const noexcept;
  /** @brief Core::copiesLeftBeforeStart() of message_uuid: the recipients whose copy left before this run and is not acknowledged yet. */
  [[nodiscard]] VNumberSet copiesLeftBeforeStart( const QUuid& message_uuid ) const;

  /** @brief The containers that differ from whole's, by name: what the verify mode reports of a domain no signal marked. */
  [[nodiscard]] QStringList differences( const CoreStateChats& whole ) const;

private:
  QHash<VNumber, ChatMessage> m_lastMessages;
  QHash<VNumber, ChatLastReaction> m_lastReactions;
  QHash<VNumber, int> m_unreadCounts;
  QHash<VNumber, int> m_unreadMentionCounts;
  QHash<VNumber, int> m_unreadCountsAtLoad;
  QHash<VNumber, int> m_unreadMentionCountsAtLoad;
  QSet<VNumber> m_chatIdsWithMessages;
  QSet<VNumber> m_mutedChatIds;
  MessageRetention::Rule m_keepMessagesRule{ MessageRetention::Rule::Forever };
  QHash<VNumber, MessageRetention::Rule> m_chatKeepMessagesRules;
  bool m_keepMessagesLocked{ false };
  bool m_keepMessagesHoldBegan{ false };
  QSet<VNumber> m_archivedChatIds; /**< Archived by hand. */
  QHash<VNumber, ChatDraft> m_chatDrafts;
  QHash<VNumber, QUuid> m_pinnedMessageUuids;
  QHash<VNumber, std::pair<int, QList<VNumber>>> m_waitingMessages; /**< The count and the recipients owed, per chat with any. */
  QHash<VNumber, QHash<VNumber, ChatActivity>> m_chatActivities;
  QHash<VNumber, QList<VNumber>> m_typingUsers;
  QHash<VNumber, QList<ChatMessage>> m_systemLines;
  QHash<QUuid, GroupAcceptance> m_groupAcceptances;
  MessageChangeConfig m_messageChangeConfig;
  QHash<QUuid, VNumberSet> m_copiesLeftBeforeStart;
};

inline const QHash<VNumber, ChatMessage>& CoreStateChats::lastMessages() const noexcept { return m_lastMessages; }
inline const QHash<VNumber, ChatLastReaction>& CoreStateChats::lastReactions() const noexcept { return m_lastReactions; }
inline const QHash<VNumber, int>& CoreStateChats::unreadCounts() const noexcept { return m_unreadCounts; }
inline const QHash<VNumber, int>& CoreStateChats::unreadMentionCounts() const noexcept { return m_unreadMentionCounts; }
inline const QHash<VNumber, int>& CoreStateChats::unreadCountsAtLoad() const noexcept { return m_unreadCountsAtLoad; }
inline const QHash<VNumber, int>& CoreStateChats::unreadMentionCountsAtLoad() const noexcept { return m_unreadMentionCountsAtLoad; }
inline const QSet<VNumber>& CoreStateChats::chatIdsWithMessages() const noexcept { return m_chatIdsWithMessages; }
inline MessageRetention::Rule CoreStateChats::keepMessagesRule() const noexcept { return m_keepMessagesRule; }
inline bool CoreStateChats::isKeepMessagesLocked() const noexcept { return m_keepMessagesLocked; }
inline bool CoreStateChats::keepMessagesHoldBegan() const noexcept { return m_keepMessagesHoldBegan; }
inline const QHash<VNumber, MessageRetention::Rule>& CoreStateChats::chatKeepMessagesRules() const noexcept { return m_chatKeepMessagesRules; }
inline const MessageChangeConfig& CoreStateChats::messageChangeConfig() const noexcept { return m_messageChangeConfig; }

#endif // MM_CORESTATECHATS_H
